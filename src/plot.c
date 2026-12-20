/*
 * Console visualization rendering for 1D and 2D histograms and sparklines.
 */

#include "histo/plot.h"
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
    bool   oom;
} histo_strbuf_t;

static void sb_init(histo_strbuf_t *sb) {
    sb->cap = 1024;
    sb->len = 0;
    sb->oom = false;
    sb->data = (char *)malloc(sb->cap);
    if (!sb->data) {
        sb->oom = true;
        sb->cap = 0;
    } else {
        sb->data[0] = '\0';
    }
}

static bool sb_reserve(histo_strbuf_t *sb, size_t extra) {
    if (sb->oom) return false;
    if (extra > ((size_t)-1) - sb->len - 1) {
        sb->oom = true;
        return false;
    }
    if (sb->len + extra + 1 <= sb->cap) return true;
    size_t new_cap = sb->cap ? sb->cap : 1024;
    while (new_cap < sb->len + extra + 1) {
        if (new_cap > ((size_t)-1) / 2) {
            sb->oom = true;
            return false;
        }
        new_cap *= 2;
    }
    char *next = (char *)realloc(sb->data, new_cap);
    if (!next) {
        sb->oom = true;
        return false;
    }
    sb->data = next;
    sb->cap = new_cap;
    return true;
}

static void sb_putc(histo_strbuf_t *sb, char c) {
    if (!sb_reserve(sb, 1)) return;
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
}

static void sb_puts(histo_strbuf_t *sb, const char *s) {
    if (!s) return;
    size_t slen = strlen(s);
    if (!sb_reserve(sb, slen)) return;
    memcpy(sb->data + sb->len, s, slen);
    sb->len += slen;
    sb->data[sb->len] = '\0';
}

static void sb_printf(histo_strbuf_t *sb, const char *fmt, ...) {
    if (sb->oom || !fmt) return;
    va_list ap, ap_copy;
    va_start(ap, fmt);
    va_copy(ap_copy, ap);
    int needed = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (needed < 0) {
        va_end(ap_copy);
        return;
    }
    if (!sb_reserve(sb, (size_t)needed)) {
        va_end(ap_copy);
        return;
    }
    vsnprintf(sb->data + sb->len, (size_t)needed + 1, fmt, ap_copy);
    va_end(ap_copy);
    sb->len += (size_t)needed;
}

static int plot_strcasecmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        ++a;
        ++b;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static int utf8_cols_n(const char *s, size_t n) {
    int cols = 0;
    for (size_t i = 0; i < n; ++i) {
        if ((((unsigned char)s[i]) & 0xC0) != 0x80) cols++;
    }
    return cols;
}

static bool validate_plot_options(const histo_plot_options_t *opts, histo_plot_options_t *resolved) {
    *resolved = histo_plot_default_options();
    if (!opts) return true;
    if (opts->struct_size == 0) {
        *resolved = *opts;
        resolved->struct_size = (uint32_t)sizeof(histo_plot_options_t);
    } else if (opts->struct_size != (uint32_t)offsetof(histo_plot_options_t, format) &&
               opts->struct_size != (uint32_t)sizeof(histo_plot_options_t)) {
        /* Only accept known ABI milestone sizes (v1 core fields, or current full struct). */
        return false;
    } else {
        memcpy(resolved, opts, opts->struct_size);
        resolved->struct_size = (uint32_t)sizeof(histo_plot_options_t);
    }
    if (resolved->num_annotations > 0 && !resolved->annotations) {
        return false;
    }
    if (!histo_plot_format_is_supported(resolved->format)) {
        return false;
    }
    if (resolved->format == HISTO_PLOT_FORMAT_TERMINAL && resolved->width <= 0) {
        resolved->width = 80;
    }
    return true;
}

histo_plot_style_t histo_plot_style_from_name(const char *name) {
    if (!name || !*name) return HISTO_PLOT_STYLE_BLOCKS;
    if (plot_strcasecmp(name, "ascii") == 0) return HISTO_PLOT_STYLE_ASCII;
    if (plot_strcasecmp(name, "shaded") == 0) return HISTO_PLOT_STYLE_SHADED;
    if (plot_strcasecmp(name, "sparkline") == 0) return HISTO_PLOT_STYLE_SPARKLINE;
    return HISTO_PLOT_STYLE_BLOCKS;
}

histo_plot_format_t histo_plot_format_from_name(const char *name) {
    if (!name || !*name) return HISTO_PLOT_FORMAT_TERMINAL;
    if (plot_strcasecmp(name, "terminal") == 0 ||
        plot_strcasecmp(name, "ansi") == 0 ||
        plot_strcasecmp(name, "console") == 0 ||
        plot_strcasecmp(name, "text") == 0) {
        return HISTO_PLOT_FORMAT_TERMINAL;
    }
    return HISTO_PLOT_FORMAT_TERMINAL;
}

const char* histo_plot_format_name(histo_plot_format_t fmt) {
    switch (fmt) {
        case HISTO_PLOT_FORMAT_TERMINAL: return "terminal";
        default:                         return "unknown";
    }
}

bool histo_plot_format_is_supported(histo_plot_format_t fmt) {
    return fmt == HISTO_PLOT_FORMAT_TERMINAL;
}

histo_plot_options_t histo_plot_default_options(void) {
    histo_plot_options_t opts;
    memset(&opts, 0, sizeof(opts));
    opts.struct_size = (uint32_t)sizeof(histo_plot_options_t);
    opts.width = 80;
    opts.style = HISTO_PLOT_STYLE_BLOCKS;
    opts.palette = HISTO_PALETTE_VIRIDIS;
    opts.use_color = false;
    opts.log_scale = false;
    opts.show_errors = false;
    opts.title = NULL;
    opts.stats_mode = HISTO_STATS_DEFAULT;
    opts.annotations = NULL;
    opts.num_annotations = 0;
    opts.format = HISTO_PLOT_FORMAT_TERMINAL;
    opts.height = 0;
    opts.x_label = NULL;
    opts.y_label = NULL;
    return opts;
}

static void format_weight_str(double val, char *buf, size_t cap) {
    if (val == floor(val) && val >= 0.0 && val < 1e12) {
        snprintf(buf, cap, "%.0f", val);
    } else {
        snprintf(buf, cap, "%.4g", val);
    }
}

static void render_stats_box(histo_strbuf_t *sb, const histo_t *h, double total_w,
                             const histo_plot_options_t *opts) {
    bool is_ascii = (opts->style == HISTO_PLOT_STYLE_ASCII);
    if (opts->stats_mode == HISTO_STATS_NONE) return;

    /* Preserve exact legacy 5-column layout for default mode */
    if (opts->stats_mode == HISTO_STATS_DEFAULT) {
        if (total_w <= 0.0) return;
        double mean = 0.0, sdev = 0.0, med = 0.0, iqr = 0.0, mode = 0.0;
        histo_mean(h, &mean);
        histo_std_dev(h, &sdev);
        histo_median(h, &med);
        histo_iqr(h, &iqr);
        histo_mode_continuous(h, &mode);

        char s_mean[32], s_sdev[32], s_med[32], s_iqr[32], s_mode[32];
        snprintf(s_mean, sizeof(s_mean), "Mean: %-6.4g", mean);
        snprintf(s_sdev, sizeof(s_sdev), "StdDev: %-5.4g", sdev);
        snprintf(s_med, sizeof(s_med), "Median: %-5.4g", med);
        snprintf(s_iqr, sizeof(s_iqr), "IQR: %-6.4g", iqr);
        snprintf(s_mode, sizeof(s_mode), "Mode: %-6.4g", mode);

        int inner_width = 75;
        if (is_ascii) {
            sb_puts(sb, "+-- Statistics ");
            for (int k = 0; k < inner_width - 14; ++k) sb_putc(sb, '-');
            sb_puts(sb, "+\n");
            sb_printf(sb, "| %-12s | %-13s | %-13s | %-11s | %-12s |\n",
                      s_mean, s_sdev, s_med, s_iqr, s_mode);
            sb_putc(sb, '+');
            for (int k = 0; k < inner_width; ++k) sb_putc(sb, '-');
            sb_puts(sb, "+\n");
        } else {
            sb_puts(sb, "┌─ Statistics ");
            for (int k = 0; k < inner_width - 13; ++k) sb_puts(sb, "─");
            sb_puts(sb, "┐\n");
            sb_printf(sb, "│ %-12s │ %-13s │ %-13s │ %-11s │ %-12s │\n",
                      s_mean, s_sdev, s_med, s_iqr, s_mode);
            sb_puts(sb, "└");
            for (int k = 0; k < inner_width; ++k) sb_puts(sb, "─");
            sb_puts(sb, "┘\n");
        }
        return;
    }

    /* Dynamic wrapping layout for AUGMENT / REPLACE */
    bool include_builtin = (opts->stats_mode == HISTO_STATS_AUGMENT) && (h != NULL) && (total_w > 0.0);
    size_t max_cells = (include_builtin ? 5 : 0) + opts->num_annotations;
    if (max_cells == 0) return;

    char **cells = (char **)calloc(max_cells, sizeof(char *));
    if (!cells) {
        sb->oom = true;
        return;
    }

    size_t ncells = 0;
    if (include_builtin) {
        double mean = 0.0, sdev = 0.0, med = 0.0, iqr = 0.0, mode = 0.0;
        histo_mean(h, &mean);
        histo_std_dev(h, &sdev);
        histo_median(h, &med);
        histo_iqr(h, &iqr);
        histo_mode_continuous(h, &mode);

        const char *labels[5] = { "Mean", "StdDev", "Median", "IQR", "Mode" };
        double vals[5];
        vals[0] = mean; vals[1] = sdev; vals[2] = med; vals[3] = iqr; vals[4] = mode;
        for (int idx = 0; idx < 5; ++idx) {
            char tmp[48];
            snprintf(tmp, sizeof(tmp), "%s: %.4g", labels[idx], vals[idx]);
            size_t len = strlen(tmp);
            cells[ncells] = (char *)malloc(len + 1);
            if (cells[ncells]) {
                memcpy(cells[ncells], tmp, len + 1);
                ncells++;
            } else {
                sb->oom = true;
            }
        }
    }

    for (size_t i = 0; i < opts->num_annotations; ++i) {
        const char *k = opts->annotations[i].key;
        const char *v = opts->annotations[i].value;
        if ((!k || !*k) && (!v || !*v)) continue;
        size_t klen = k ? strlen(k) : 0;
        size_t vlen = v ? strlen(v) : 0;
        size_t blen = klen + vlen + 4;
        char *cell = (char *)malloc(blen);
        if (!cell) {
            sb->oom = true;
            continue;
        }
        if (k && *k && v && *v) {
            snprintf(cell, blen, "%s: %s", k, v);
        } else if (k && *k) {
            snprintf(cell, blen, "%s", k);
        } else {
            snprintf(cell, blen, "%s", v);
        }
        cells[ncells++] = cell;
    }

    if (ncells == 0) {
        free(cells);
        return;
    }

    int inner_width = opts->width - 2;
    if (inner_width < 38) inner_width = 38;
    if (inner_width > 120) inner_width = 120;

    if (is_ascii) {
        sb_puts(sb, "+-- Statistics ");
        int dashes = inner_width - 14;
        for (int k = 0; k < dashes; ++k) sb_putc(sb, '-');
        sb_puts(sb, "+\n");
    } else {
        sb_puts(sb, "┌─ Statistics ");
        int dashes = inner_width - 13;
        for (int k = 0; k < dashes; ++k) sb_puts(sb, "─");
        sb_puts(sb, "┐\n");
    }

    size_t idx = 0;
    while (idx < ncells) {
        char line_buf[512];
        size_t used = 0;
        int vis_len = 0;
        line_buf[0] = '\0';
        size_t row_start = idx;
        while (idx < ncells) {
            const char *cell = cells[idx];
            size_t cell_bytes = strlen(cell);
            const char *sep_str = (idx == row_start) ? " " : (is_ascii ? " | " : " │ ");
            size_t sep_bytes = strlen(sep_str);
            int sep_cols = (idx == row_start) ? 1 : 3;
            int clen = utf8_cols_n(cell, cell_bytes);
            if (idx > row_start && vis_len + sep_cols + clen + 1 > inner_width) {
                break;
            }
            if (used + sep_bytes + cell_bytes + 1 > sizeof(line_buf)) {
                if (idx > row_start) break;
                /* Overlong first cell: truncate on a UTF-8 boundary. */
                cell_bytes = sizeof(line_buf) - used - sep_bytes - 1;
                while (cell_bytes > 0 && (((unsigned char)cell[cell_bytes]) & 0xC0) == 0x80) cell_bytes--;
                clen = utf8_cols_n(cell, cell_bytes);
            }
            memcpy(line_buf + used, sep_str, sep_bytes);
            used += sep_bytes;
            memcpy(line_buf + used, cell, cell_bytes);
            used += cell_bytes;
            line_buf[used] = '\0';
            vis_len += sep_cols + clen;
            idx++;
            if (vis_len >= inner_width - 1) break;
        }
        int pad = inner_width - vis_len;
        if (pad < 0) pad = 0;

        sb_puts(sb, is_ascii ? "|" : "│");
        sb_puts(sb, line_buf);
        for (int p = 0; p < pad; ++p) sb_putc(sb, ' ');
        sb_puts(sb, is_ascii ? "|\n" : "│\n");
    }

    if (is_ascii) {
        sb_putc(sb, '+');
        for (int k = 0; k < inner_width; ++k) sb_putc(sb, '-');
        sb_puts(sb, "+\n");
    } else {
        sb_puts(sb, "└");
        for (int k = 0; k < inner_width; ++k) sb_puts(sb, "─");
        sb_puts(sb, "┘\n");
    }

    for (size_t i = 0; i < ncells; ++i) free(cells[i]);
    free(cells);
}

static void render_1d_console(histo_strbuf_t *sb, const histo_t *h, const histo_plot_options_t *opts) {
    static const char *const UNICODE_BLOCKS[9] = {
        " ", "▏", "▎", "▍", "▌", "▋", "▊", "▉", "█"
    };

    uint32_t nbins = histo_nbins(h);
    double total_w = histo_total_weight(h);
    uint64_t n_fills = histo_num_entries(h);

    double max_content = 0.0;
    int max_bounds_len = 0;
    int max_count_len = 0;
    int max_err_len = 0;
    bool is_ascii = (opts->style == HISTO_PLOT_STYLE_ASCII);

    for (uint32_t i = 0; i < nbins; ++i) {
        double lower = 0.0, upper = 0.0, content = 0.0, err = 0.0;
        histo_bin_bounds(h, i, &lower, &upper);
        histo_bin_content(h, i, &content);
        if (content > max_content) max_content = content;

        char b_tmp[64];
        int blen = snprintf(b_tmp, sizeof(b_tmp), "[%6.2f, %6.2f)", lower, upper);
        if (blen < 0) blen = 0;
        if (blen >= (int)sizeof(b_tmp)) blen = (int)sizeof(b_tmp) - 1;
        if (blen > max_bounds_len) max_bounds_len = blen;

        char c_tmp[64];
        format_weight_str(content, c_tmp, sizeof(c_tmp));
        int clen = (int)strlen(c_tmp);
        if (clen > max_count_len) max_count_len = clen;

        if (opts->show_errors) {
            histo_bin_error(h, i, &err);
            if (err > 0.0) {
                char e_num[32];
                int nlen = snprintf(e_num, sizeof(e_num), "%.2g", err);
                int elen = is_ascii ? (nlen + 3) : (nlen + 4);
                if (elen > max_err_len) max_err_len = elen;
            }
        }
    }

    if (max_bounds_len < 16) max_bounds_len = 16;
    if (max_count_len < 6) max_count_len = 6;

    if (opts->title && *opts->title) {
        char tot_str[32];
        format_weight_str(total_w, tot_str, sizeof(tot_str));
        if (opts->use_color) {
            sb_printf(sb, "\033[1m%s\033[0m (Entries: %llu, Total Weight: %s)\n",
                      opts->title, (unsigned long long)n_fills, tot_str);
        } else {
            sb_printf(sb, "%s (Entries: %llu, Total Weight: %s)\n",
                      opts->title, (unsigned long long)n_fills, tot_str);
        }
    }

    render_stats_box(sb, h, total_w, opts);

    int prefix_width = max_bounds_len + max_count_len + 6;
    int suffix_width = opts->show_errors ? max_err_len : 0;
    int bar_max_chars = opts->width - prefix_width - suffix_width - 2;
    if (bar_max_chars < 5) bar_max_chars = 5;

    double max_scaled = max_content;
    if (opts->log_scale && max_content > 0.0) {
        max_scaled = log10(max_content + 1.0);
    }

    for (uint32_t i = 0; i < nbins; ++i) {
        double lower = 0.0, upper = 0.0, content = 0.0, err = 0.0;
        histo_bin_bounds(h, i, &lower, &upper);
        histo_bin_content(h, i, &content);
        if (opts->show_errors) {
            histo_bin_error(h, i, &err);
        }

        char bounds_str[64];
        snprintf(bounds_str, sizeof(bounds_str), "[%6.2f, %6.2f)", lower, upper);

        char count_str[64];
        format_weight_str(content, count_str, sizeof(count_str));

        const char *sep = is_ascii ? "|" : "│";
        sb_printf(sb, "%-*s %s %*s %s ", max_bounds_len, bounds_str, sep, max_count_len, count_str, sep);

        if (max_scaled <= 0.0 || content <= 0.0) {
            sb_putc(sb, '\n');
            continue;
        }

        double val_scaled = opts->log_scale ? log10(content + 1.0) : content;
        double frac_total = val_scaled / max_scaled;
        if (isnan(frac_total)) frac_total = isinf(val_scaled) ? 1.0 : 0.0;
        if (frac_total < 0.0) frac_total = 0.0;
        if (frac_total > 1.0) frac_total = 1.0;
        double bar_len_exact = frac_total * (double)bar_max_chars;

        if (opts->use_color) {
            char color_ansi[32] = "";
            histo_palette_sample_ansi_fg(opts->palette, frac_total, color_ansi, sizeof(color_ansi));
            sb_puts(sb, color_ansi);
        }

        if (is_ascii) {
            int full_chars = (int)bar_len_exact;
            for (int k = 0; k < full_chars; ++k) {
                sb_putc(sb, '#');
            }
            if (opts->show_errors && err > 0.0 && full_chars < bar_max_chars) {
                sb_printf(sb, " +/-%.2g", err);
            }
        } else if (opts->style == HISTO_PLOT_STYLE_SHADED) {
            int full_chars = (int)bar_len_exact;
            for (int k = 0; k < full_chars; ++k) {
                sb_puts(sb, "█");
            }
        } else {
            int full_chars = (int)bar_len_exact;
            int remainder_eighths = (int)((bar_len_exact - (double)full_chars) * 8.0);
            if (remainder_eighths < 0) remainder_eighths = 0;
            if (remainder_eighths > 8) remainder_eighths = 8;

            for (int k = 0; k < full_chars; ++k) {
                sb_puts(sb, "█");
            }
            if (remainder_eighths > 0 && full_chars < bar_max_chars) {
                sb_puts(sb, UNICODE_BLOCKS[remainder_eighths]);
            }
            if (opts->show_errors && err > 0.0) {
                if (opts->use_color) sb_puts(sb, "\033[0m\033[90m");
                sb_printf(sb, " ╎±%.2g╎", err);
            }
        }

        if (opts->use_color) {
            sb_puts(sb, "\033[0m");
        }
        sb_putc(sb, '\n');
    }

    double uflow = histo_underflow(h);
    double oflow = histo_overflow(h);
    uint64_t n_nan = histo_nan_count(h);

    char uflow_str[32], oflow_str[32], tot_str[32];
    format_weight_str(uflow, uflow_str, sizeof(uflow_str));
    format_weight_str(oflow, oflow_str, sizeof(oflow_str));
    format_weight_str(total_w, tot_str, sizeof(tot_str));

    const char *sep = is_ascii ? "|" : "│";
    sb_printf(sb, " Underflow: %s %s In-Range: %s %s Overflow: %s %s Non-Finite/NaN: %llu\n",
              uflow_str, sep, tot_str, sep, oflow_str, sep, (unsigned long long)n_nan);
}

static void render_1d_sparkline(histo_strbuf_t *sb, const histo_t *h, const histo_plot_options_t *opts) {
    static const char *const SPARKLINE_UNICODE[9] = {
        " ", "\xe2\x96\x81", "▂", "▃", "▄", "▅", "▆", "▇", "█"
    };

    uint32_t nbins = histo_nbins(h);
    double max_content = 0.0;
    for (uint32_t i = 0; i < nbins; ++i) {
        double c = 0.0;
        histo_bin_content(h, i, &c);
        if (c > max_content) max_content = c;
    }

    double max_scaled = (opts->log_scale && max_content > 0.0) ? log10(max_content + 1.0) : max_content;

    for (uint32_t i = 0; i < nbins; ++i) {
        double content = 0.0;
        histo_bin_content(h, i, &content);

        if (content <= 0.0 || max_scaled <= 0.0) {
            sb_putc(sb, ' ');
            continue;
        }

        double val_scaled = opts->log_scale ? log10(content + 1.0) : content;
        double frac = val_scaled / max_scaled;
        if (isnan(frac)) frac = isinf(val_scaled) ? 1.0 : 0.0;
        if (frac < 0.0) frac = 0.0;
        if (frac > 1.0) frac = 1.0;
        int level = (int)(frac * 8.0 + 0.5);
        if (level < 1) level = 1;
        if (level > 8) level = 8;

        if (opts->use_color) {
            char color_ansi[32] = "";
            histo_palette_sample_ansi_fg(opts->palette, frac, color_ansi, sizeof(color_ansi));
            sb_puts(sb, color_ansi);
        }

        sb_puts(sb, SPARKLINE_UNICODE[level]);

        if (opts->use_color) {
            sb_puts(sb, "\033[0m");
        }
    }

    if (opts->stats_mode != HISTO_STATS_NONE) {
        bool show_builtin = (opts->stats_mode == HISTO_STATS_DEFAULT || opts->stats_mode == HISTO_STATS_AUGMENT);
        bool show_ann = (opts->stats_mode == HISTO_STATS_AUGMENT || opts->stats_mode == HISTO_STATS_REPLACE) &&
                        (opts->num_annotations > 0);
        if (show_builtin || show_ann) {
            sb_puts(sb, "  [");
            bool need_comma = false;
            if (show_builtin) {
                double mean = 0.0, sdev = 0.0, rmin = 0.0, rmax = 0.0;
                histo_mean(h, &mean);
                histo_std_dev(h, &sdev);
                histo_range(h, &rmin, &rmax);
                uint64_t entries = histo_num_entries(h);
                sb_printf(sb, "N=%llu, range=[%.2g, %.2g), μ=%.2g, σ=%.2g",
                          (unsigned long long)entries, rmin, rmax, mean, sdev);
                need_comma = true;
            }
            if (show_ann) {
                for (size_t i = 0; i < opts->num_annotations; ++i) {
                    const char *k = opts->annotations[i].key;
                    const char *v = opts->annotations[i].value;
                    if ((!k || !*k) && (!v || !*v)) continue;
                    if (need_comma) sb_puts(sb, ", ");
                    if (k && *k && v && *v) sb_printf(sb, "%s=%s", k, v);
                    else if (k && *k) sb_puts(sb, k);
                    else sb_puts(sb, v);
                    need_comma = true;
                }
            }
            sb_putc(sb, ']');
        }
    }
    sb_putc(sb, '\n');
}

static void render_2d_heatmap(histo_strbuf_t *sb, const histo2d_t *h, const histo_plot_options_t *opts) {
    uint32_t nx = histo2d_nbins_x(h);
    uint32_t ny = histo2d_nbins_y(h);
    histo2d_axis_t ax, ay;
    histo2d_axis_x(h, &ax);
    histo2d_axis_y(h, &ay);

    double max_content = 0.0;
    for (uint32_t ix = 0; ix < nx; ++ix) {
        for (uint32_t iy = 0; iy < ny; ++iy) {
            double c = 0.0;
            histo2d_bin_content(h, ix, iy, &c);
            if (c > max_content) max_content = c;
        }
    }
    if (max_content <= 0.0) max_content = 1.0;
    double max_scaled_2d = opts->log_scale ? log10(max_content + 1.0) : max_content;
    if (!(max_scaled_2d > 0.0)) max_scaled_2d = 1.0;

    bool is_ascii = (opts->style == HISTO_PLOT_STYLE_ASCII);
    const char *hbar = is_ascii ? "--" : "──";
    const char *vbar = is_ascii ? "|" : "│";

    if (opts->title && *opts->title) {
        sb_printf(sb, "\n%s %s %s\n", hbar, opts->title, hbar);
    } else {
        sb_printf(sb, "\n%s 2D Histogram Heatmap (%u x %u bins, Entries: %llu, Weight: %.4g) %s\n",
                  hbar, nx, ny, (unsigned long long)histo2d_num_entries(h), histo2d_total_weight(h), hbar);
    }

    if ((opts->stats_mode == HISTO_STATS_AUGMENT || opts->stats_mode == HISTO_STATS_REPLACE) &&
        opts->num_annotations > 0) {
        render_stats_box(sb, NULL, 0.0, opts);
    }

    for (int iy = (int)ny - 1; iy >= 0; --iy) {
        double ymin_b = 0.0, ymax_b = 0.0, dummy_x0 = 0.0, dummy_x1 = 0.0;
        histo2d_bin_bounds(h, 0, (uint32_t)iy, &dummy_x0, &dummy_x1, &ymin_b, &ymax_b);
        sb_printf(sb, "%7.2f %s ", 0.5 * (ymin_b + ymax_b), vbar);

        for (uint32_t ix = 0; ix < nx; ++ix) {
            double c = 0.0;
            histo2d_bin_content(h, ix, (uint32_t)iy, &c);
            double frac = (c > 0.0) ? ((opts->log_scale ? log10(c + 1.0) : c) / max_scaled_2d) : 0.0;
            if (isnan(frac)) frac = isinf(c) ? 1.0 : 0.0;
            if (frac > 1.0) frac = 1.0;
            if (opts->use_color) {
                char bg[32];
                histo_palette_sample_ansi_bg(opts->palette, frac, bg, sizeof(bg));
                sb_printf(sb, "%s  \033[0m", bg);
            } else {
                static const char density[] = " .:-=+*#%@";
                int idx = (int)(frac * 9.0);
                if (idx < 0) idx = 0;
                if (idx > 9) idx = 9;
                sb_printf(sb, "%c ", density[idx]);
            }
        }
        sb_printf(sb, " %s\n", vbar);
    }

    sb_puts(sb, is_ascii ? "        +" : "        └");
    for (uint32_t ix = 0; ix < nx; ++ix) sb_puts(sb, hbar);
    sb_puts(sb, is_ascii ? "-+\n" : "─┘\n");

    sb_puts(sb, "         ");
    sb_printf(sb, "%-7.2f", ax.min);
    int mid_pad = (int)(nx * 2) - 14;
    if (mid_pad > 0) {
        for (int p = 0; p < mid_pad / 2; ++p) sb_putc(sb, ' ');
        sb_printf(sb, "%-7.2f", 0.5 * (ax.min + ax.max));
        for (int p = 0; p < (mid_pad - mid_pad / 2); ++p) sb_putc(sb, ' ');
    }
    sb_printf(sb, "%7.2f\n", ax.max);

    if (opts->use_color) {
        sb_puts(sb, "\n  Intensity: 0.00 ");
        for (int step = 0; step <= 20; ++step) {
            double frac = (double)step / 20.0;
            char bg[32];
            histo_palette_sample_ansi_bg(opts->palette, frac, bg, sizeof(bg));
            sb_printf(sb, "%s \033[0m", bg);
        }
        sb_printf(sb, " %.2e [%s]\n\n", max_content, histo_palette_name(opts->palette));
    } else {
        sb_printf(sb, "\n  Density scale: [ .:-=+*#%%@ ] (0.00 -> %.2e)\n\n", max_content);
    }
}

histo_status_t histo_plot_1d_buffer(const histo_t *h, const histo_plot_options_t *opts,
                                    uint8_t **out_buf, size_t *out_len) {
    if (!out_buf || !out_len) return HISTO_ERR_INVALID_ARG;
    *out_buf = NULL;
    *out_len = 0;
    if (!h) return HISTO_ERR_INVALID_ARG;

    histo_plot_options_t resolved;
    if (!validate_plot_options(opts, &resolved)) {
        return HISTO_ERR_INVALID_ARG;
    }

    histo_strbuf_t sb;
    sb_init(&sb);
    if (sb.oom) return HISTO_ERR_NOMEM;

    if (resolved.style == HISTO_PLOT_STYLE_SPARKLINE) {
        render_1d_sparkline(&sb, h, &resolved);
    } else {
        render_1d_console(&sb, h, &resolved);
    }

    if (sb.oom) {
        free(sb.data);
        return HISTO_ERR_NOMEM;
    }
    *out_buf = (uint8_t *)sb.data;
    *out_len = sb.len;
    return HISTO_OK;
}

histo_status_t histo_plot_1d_string(const histo_t *h, const histo_plot_options_t *opts, char **out_str) {
    if (!h || !out_str) return HISTO_ERR_INVALID_ARG;
    *out_str = NULL;
    uint8_t *buf = NULL;
    size_t len = 0;
    histo_status_t st = histo_plot_1d_buffer(h, opts, &buf, &len);
    if (st != HISTO_OK) return st;
    *out_str = (char *)buf;
    return HISTO_OK;
}

histo_status_t histo_plot_1d_to_sink(const histo_t *h, const histo_plot_options_t *opts,
                                     histo_plot_write_fn write_fn, void *user_data) {
    if (!h || !write_fn) return HISTO_ERR_INVALID_ARG;
    uint8_t *buf = NULL;
    size_t len = 0;
    histo_status_t st = histo_plot_1d_buffer(h, opts, &buf, &len);
    if (st != HISTO_OK) return st;
    if (buf && len > 0) {
        st = write_fn(buf, len, user_data);
    }
    histo_free_buffer(buf);
    return st;
}

histo_status_t histo_plot_1d(const histo_t *h, const histo_plot_options_t *opts, FILE *out) {
    if (!h || !out) return HISTO_ERR_INVALID_ARG;
    uint8_t *buf = NULL;
    size_t len = 0;
    histo_status_t st = histo_plot_1d_buffer(h, opts, &buf, &len);
    if (st != HISTO_OK) return st;
    if (buf) {
        if (len > 0 && fwrite(buf, 1, len, out) != len) st = HISTO_ERR_SERIALIZATION;
        histo_free_buffer(buf);
    }
    return st;
}

histo_status_t histo_plot_2d_buffer(const histo2d_t *h, const histo_plot_options_t *opts,
                                    uint8_t **out_buf, size_t *out_len) {
    if (!out_buf || !out_len) return HISTO_ERR_INVALID_ARG;
    *out_buf = NULL;
    *out_len = 0;
    if (!h) return HISTO_ERR_INVALID_ARG;

    histo_plot_options_t resolved;
    if (!validate_plot_options(opts, &resolved)) {
        return HISTO_ERR_INVALID_ARG;
    }

    histo_strbuf_t sb;
    sb_init(&sb);
    if (sb.oom) return HISTO_ERR_NOMEM;

    render_2d_heatmap(&sb, h, &resolved);

    if (sb.oom) {
        free(sb.data);
        return HISTO_ERR_NOMEM;
    }
    *out_buf = (uint8_t *)sb.data;
    *out_len = sb.len;
    return HISTO_OK;
}

histo_status_t histo_plot_2d_string(const histo2d_t *h, const histo_plot_options_t *opts, char **out_str) {
    if (!h || !out_str) return HISTO_ERR_INVALID_ARG;
    *out_str = NULL;
    uint8_t *buf = NULL;
    size_t len = 0;
    histo_status_t st = histo_plot_2d_buffer(h, opts, &buf, &len);
    if (st != HISTO_OK) return st;
    *out_str = (char *)buf;
    return HISTO_OK;
}

histo_status_t histo_plot_2d_to_sink(const histo2d_t *h, const histo_plot_options_t *opts,
                                     histo_plot_write_fn write_fn, void *user_data) {
    if (!h || !write_fn) return HISTO_ERR_INVALID_ARG;
    uint8_t *buf = NULL;
    size_t len = 0;
    histo_status_t st = histo_plot_2d_buffer(h, opts, &buf, &len);
    if (st != HISTO_OK) return st;
    if (buf && len > 0) {
        st = write_fn(buf, len, user_data);
    }
    histo_free_buffer(buf);
    return st;
}

histo_status_t histo_plot_2d(const histo2d_t *h, const histo_plot_options_t *opts, FILE *out) {
    if (!h || !out) return HISTO_ERR_INVALID_ARG;
    uint8_t *buf = NULL;
    size_t len = 0;
    histo_status_t st = histo_plot_2d_buffer(h, opts, &buf, &len);
    if (st != HISTO_OK) return st;
    if (buf) {
        if (len > 0 && fwrite(buf, 1, len, out) != len) st = HISTO_ERR_SERIALIZATION;
        histo_free_buffer(buf);
    }
    return st;
}
