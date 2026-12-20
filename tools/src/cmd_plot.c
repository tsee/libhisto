/*
 * CLI subcommand histo plot: terminal histogram and heatmap plots.
 */

#include "cli_common.h"
#include "cli_opt.h"
#include "histo/plot.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void build_plot_options(histo_plot_options_t *opts, int term_width, const char *style,
                               bool use_color, histo_palette_t palette, bool log_scale,
                               bool show_errors, bool show_stats, const char *title,
                               bool sparkline) {
    *opts = histo_plot_default_options();
    opts->width = term_width;
    opts->style = sparkline ? HISTO_PLOT_STYLE_SPARKLINE : histo_plot_style_from_name(style);
    opts->palette = palette;
    opts->use_color = use_color;
    opts->log_scale = log_scale;
    opts->show_errors = show_errors;
    opts->title = title;
    opts->stats_mode = show_stats ? HISTO_STATS_DEFAULT : HISTO_STATS_NONE;
}

int histo_cli_plot(int argc, char **argv, FILE *out, FILE *err) {
    if (!out) out = stdout;
    if (!err) err = stderr;

    int term_width = cli_get_terminal_width(80);
    const char *style = "blocks";
    const char *color_mode = "auto";
    const char *palette_name = NULL;
    histo_palette_t palette = HISTO_PALETTE_VIRIDIS;
    bool log_scale = false;
    bool show_errors = false;
    bool show_stats = true;
    bool sparkline = false;
    bool watch_mode = false;
    bool clear_screen = false;
    bool mode_2d = false;
    double scale_input = 1.0;
    const char *title = NULL;

    const cli_opt_spec_t specs[] = {
        {'W', "width", NULL, CLI_OPT_TYPE_INT, &term_width, NULL, 0, "COLS",
         "Plot width in characters (default: auto terminal width)", NULL},
        {'s', "style", NULL, CLI_OPT_TYPE_STRING, &style, NULL, 0, "STYLE",
         "Glyph style: blocks (default), ascii, shaded, sparkline", "blocks"},
        {'S', "sparkline", NULL, CLI_OPT_TYPE_BOOL, &sparkline, NULL, 0, NULL,
         "Render compact single-line sparkline", NULL},
        {0, "scale-input", NULL, CLI_OPT_TYPE_DOUBLE, &scale_input, NULL, 0, "FACTOR",
         "Multiply incoming measurements by scale factor (e.g. 1e-3 for ns->us)", "1.0"},
        {'c', "color", NULL, CLI_OPT_TYPE_STRING, &color_mode, NULL, 0, "MODE",
         "Color mode: auto (default), always, never", "auto"},
        {'p', "palette", "colormap", CLI_OPT_TYPE_STRING, &palette_name, NULL, 0, "NAME",
         "Color palette: viridis (default), plasma, inferno, magma, turbo, cividis, grayscale, rainbow", "viridis"},
        {'l', "log", NULL, CLI_OPT_TYPE_BOOL, &log_scale, NULL, 0, NULL,
         "Use logarithmic scale for bar lengths / 2D intensity", NULL},
        {'e', "errors", NULL, CLI_OPT_TYPE_BOOL, &show_errors, NULL, 0, NULL,
         "Display error bars (1D mode when sum_w2 is tracked)", NULL},
        {0, "2d", NULL, CLI_OPT_TYPE_BOOL, &mode_2d, NULL, 0, NULL,
         "Render in 2D bivariate heatmap mode", NULL},
        {0, "stats", NULL, CLI_OPT_TYPE_BOOL, &show_stats, NULL, CLI_OPT_FLAG_SET_TRUE, NULL,
         "Show full statistical summary header/footer (default: ON)", NULL},
        {0, "no-stats", NULL, CLI_OPT_TYPE_BOOL, &show_stats, NULL, CLI_OPT_FLAG_SET_FALSE, NULL,
         "Suppress statistical summary header", NULL},
        {0, "title", NULL, CLI_OPT_TYPE_STRING, &title, NULL, 0, "TITLE",
         "Set custom plot title", NULL},
        {'w', "watch", NULL, CLI_OPT_TYPE_BOOL, &watch_mode, NULL, 0, NULL,
         "Continuously render incoming snapshots from stream", NULL},
        {0, "clear", NULL, CLI_OPT_TYPE_BOOL, &clear_screen, NULL, 0, NULL,
         "Clear entire screen between updates", NULL}
    };

    cli_opt_parser_t parser;
    cli_opt_init(&parser, specs, sizeof(specs) / sizeof(specs[0]),
                 "histo-plot", "[OPTIONS] [HISTOGRAM_FILE...]",
                 "Renders 1D distributions and 2D bivariate heatmaps as ASCII / Unicode terminal charts.");

    int rc = cli_opt_parse(&parser, argc, argv, 1);
    if (rc < 0) {
        cli_opt_print_help(&parser, out);
        cli_opt_free(&parser);
        return 0;
    }
    if (rc > 0) {
        fprintf(err, "%s\n", cli_opt_error(&parser));
        cli_opt_free(&parser);
        return 1;
    }

    if (palette_name) {
        palette = histo_palette_from_name(palette_name);
    }
    if (strcmp(style, "sparkline") == 0) {
        sparkline = true;
    }

    bool use_color = false;
    if (strcmp(color_mode, "always") == 0) {
        use_color = true;
    } else if (strcmp(color_mode, "never") == 0) {
        use_color = false;
    } else {
        use_color = (out == stdout) && cli_is_stdout_tty();
    }

    histo_plot_options_t plot_opts;
    build_plot_options(&plot_opts, term_width, style, use_color, palette,
                       log_scale, show_errors, show_stats, title, sparkline);

    const char *default_files[] = {"-"};
    const char **files = (parser.num_positionals > 0) ? parser.positionals : default_files;
    int nfiles = (parser.num_positionals > 0) ? parser.num_positionals : 1;

    for (int f = 0; f < nfiles; ++f) {
        FILE *in_fp = NULL;
        if (strcmp(files[f], "-") == 0) {
            in_fp = stdin;
        } else {
            in_fp = fopen(files[f], "rb");
            if (!in_fp) {
                fprintf(err, "Error: Cannot open file '%s'\n", files[f]);
                continue;
            }
        }

        cli_input_format_t fmt = cli_detect_stream_format(in_fp);
        if (fmt == CLI_INPUT_BINARY_HISTO || fmt == CLI_INPUT_JSON_HISTO || fmt == CLI_INPUT_BPFTRACE_HISTO) {
            histo2d_t *h2d = NULL;
            if (watch_mode) {
                while (cli_read_histo2d_from_stream(in_fp, &h2d) == HISTO_OK) {
                    if (clear_screen) {
                        fprintf(out, "\033[2J\033[H");
                    } else {
                        fprintf(out, "\033[H");
                    }
                    histo_plot_2d(h2d, &plot_opts, out);
                    histo2d_destroy(h2d);
                    h2d = NULL;
                }
                if (!h2d) {
                    histo_t *h = NULL;
                    while (cli_read_histogram_from_stream(in_fp, &h) == HISTO_OK) {
                        if (clear_screen) {
                            fprintf(out, "\033[2J\033[H");
                        } else {
                            fprintf(out, "\033[H");
                        }
                        histo_plot_1d(h, &plot_opts, out);
                        histo_destroy(h);
                        h = NULL;
                    }
                }
            } else {
                histo_t *in_h = NULL;
                histo2d_t *in_h2d = NULL;
                if (cli_read_any_histogram_from_stream(in_fp, &in_h, &in_h2d) == HISTO_OK) {
                    if (in_h2d) {
                        histo_plot_2d(in_h2d, &plot_opts, out);
                        histo2d_destroy(in_h2d);
                    } else if (in_h) {
                        histo_plot_1d(in_h, &plot_opts, out);
                        histo_destroy(in_h);
                    }
                } else {
                    fprintf(err, "Error: Failed to deserialize histogram from '%s'\n", files[f]);
                }
            }
        } else {
            /* Raw numbers / text: ingest into auto-ranged histogram on the fly */
            char line[2048];
            size_t count = 0, cap = 1024;
            double *samples = (double *)malloc(cap * sizeof(double));
            if (!samples) {
                fprintf(err, "Error: Out of memory reading '%s'\n", files[f]);
                if (in_fp != stdin) fclose(in_fp);
                return 1;
            }
            while (fgets(line, sizeof(line), in_fp)) {
                char *p = line;
                while (*p && isspace((unsigned char)*p)) p++;
                if (*p == '\0' || *p == '#') continue;
                char *endp = NULL;
                double val = strtod(p, &endp);
                if (endp != p) {
                    if (count >= cap) {
                        size_t new_cap = cap * 2;
                        double *next = (double *)realloc(samples, new_cap * sizeof(double));
                        if (!next) {
                            fprintf(err, "Error: Out of memory reading '%s'\n", files[f]);
                            free(samples);
                            if (in_fp != stdin) fclose(in_fp);
                            return 1;
                        }
                        samples = next;
                        cap = new_cap;
                    }
                    samples[count++] = val * (scale_input > 0.0 ? scale_input : 1.0);
                }
            }

            if (count > 0) {
                histo_t *h = histo_create_auto(count, samples, HISTO_BIN_RULE_AUTO, HISTO_FLAG_TRACK_SUMW2);
                if (h) {
                    histo_plot_1d(h, &plot_opts, out);
                    histo_destroy(h);
                }
            }
            free(samples);
        }

        if (in_fp != stdin) fclose(in_fp);
    }

    cli_opt_free(&parser);
    return 0;
}
