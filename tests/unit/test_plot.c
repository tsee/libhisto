/*
 * Unit tests for core C console plotting, palettes, and custom annotations.
 */

#include "unity.h"
#include "histo/histo.h"
#include "histo/histo2d.h"
#include "histo/plot.h"
#include <stdio.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

void test_plot_defaults_and_styles(void) {
    histo_plot_options_t opts = histo_plot_default_options();
    TEST_ASSERT_EQUAL_UINT32((uint32_t)sizeof(histo_plot_options_t), opts.struct_size);
    TEST_ASSERT_EQUAL_INT(80, opts.width);
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_STYLE_BLOCKS, opts.style);
    TEST_ASSERT_EQUAL_INT(HISTO_PALETTE_VIRIDIS, opts.palette);
    TEST_ASSERT_FALSE(opts.use_color);
    TEST_ASSERT_FALSE(opts.log_scale);
    TEST_ASSERT_FALSE(opts.show_errors);
    TEST_ASSERT_NULL(opts.title);
    TEST_ASSERT_EQUAL_INT(HISTO_STATS_DEFAULT, opts.stats_mode);
    TEST_ASSERT_NULL(opts.annotations);
    TEST_ASSERT_EQUAL_UINT(0, opts.num_annotations);

    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_STYLE_BLOCKS, histo_plot_style_from_name("blocks"));
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_STYLE_BLOCKS, histo_plot_style_from_name("unicode"));
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_STYLE_ASCII, histo_plot_style_from_name("ASCII"));
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_STYLE_SHADED, histo_plot_style_from_name("shaded"));
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_STYLE_SPARKLINE, histo_plot_style_from_name("sparkline"));
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_STYLE_BLOCKS, histo_plot_style_from_name(NULL));

    TEST_ASSERT_EQUAL_INT(HISTO_PALETTE_TURBO, histo_palette_from_name("turbo"));
    TEST_ASSERT_EQUAL_STRING("turbo", histo_palette_name(HISTO_PALETTE_TURBO));
}

void test_plot_1d_styles_and_options(void) {
    histo_t *h = histo_create_uniform(5, 0.0, 10.0, HISTO_FLAG_TRACK_SUMW2);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill(h, 1.0);
    histo_fill(h, 3.0);
    histo_fill(h, 3.0);
    histo_fill(h, 5.0);
    histo_fill(h, -1.0);
    histo_fill(h, 12.0);

    histo_plot_options_t opts = histo_plot_default_options();
    opts.title = "Latency";
    opts.style = HISTO_PLOT_STYLE_ASCII;
    opts.show_errors = true;
    opts.log_scale = true;

    char *out = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_NOT_NULL(strstr(out, "Latency"));
    TEST_ASSERT_NOT_NULL(strstr(out, "+-- Statistics"));
    TEST_ASSERT_NOT_NULL(strstr(out, "#"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Underflow: 1"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Overflow: 1"));
    histo_free_buffer(out);

    /* Color & Shaded */
    opts.style = HISTO_PLOT_STYLE_SHADED;
    opts.use_color = true;
    opts.palette = HISTO_PALETTE_PLASMA;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "\033[38;2;"));
    histo_free_buffer(out);

    /* Sparkline */
    opts.style = HISTO_PLOT_STYLE_SPARKLINE;
    opts.use_color = false;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "[N="));
    histo_free_buffer(out);

    /* Stream output */
    FILE *tmp = tmpfile();
    if (tmp) {
        TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d(h, NULL, tmp));
        fflush(tmp);
        fclose(tmp);
    }

    histo_destroy(h);
}

void test_plot_1d_annotations_and_modes(void) {
    histo_t *h = histo_create_uniform(4, 0.0, 4.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill(h, 0.5);
    histo_fill(h, 1.5);
    histo_fill(h, 2.5);

    const histo_annotation_t anns[4] = {
        {"p99.9", "42.1ms"},
        {"QPS", "12,450/s"},
        {"Err%", "0.03%"},
        {"Host", "api-01"}
    };

    /* NONE */
    histo_plot_options_t opts = histo_plot_default_options();
    opts.stats_mode = HISTO_STATS_NONE;
    char *out = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NULL(strstr(out, "Statistics"));
    histo_free_buffer(out);

    /* AUGMENT with narrow width to verify row wrapping */
    opts.stats_mode = HISTO_STATS_AUGMENT;
    opts.width = 48;
    opts.annotations = anns;
    opts.num_annotations = 4;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "Mean:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "p99.9: 42.1ms"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Host: api-01"));
    histo_free_buffer(out);

    /* REPLACE */
    opts.stats_mode = HISTO_STATS_REPLACE;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NULL(strstr(out, "Mean:"));
    TEST_ASSERT_NOT_NULL(strstr(out, "QPS: 12,450/s"));
    histo_free_buffer(out);

    /* Sparkline REPLACE */
    opts.style = HISTO_PLOT_STYLE_SPARKLINE;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "p99.9=42.1ms"));
    TEST_ASSERT_NULL(strstr(out, "μ="));
    histo_free_buffer(out);

    histo_destroy(h);
}

void test_plot_2d_and_errors(void) {
    histo2d_t *h2 = histo2d_create_uniform(4, 0.0, 4.0, 3, 0.0, 3.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h2);
    histo2d_fill(h2, 1.0, 1.0);
    histo2d_fill(h2, 2.0, 2.0);

    const histo_annotation_t ann[1] = {{"Corr", "0.99"}};
    histo_plot_options_t opts = histo_plot_default_options();
    opts.title = "2D Heat";
    opts.palette = HISTO_PALETTE_TURBO;
    opts.stats_mode = HISTO_STATS_AUGMENT;
    opts.annotations = ann;
    opts.num_annotations = 1;

    char *out = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_2d_string(h2, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "2D Heat"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Corr: 0.99"));
    TEST_ASSERT_NOT_NULL(strstr(out, "Density scale"));
    histo_free_buffer(out);

    /* Error branches */
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_string(NULL, NULL, &out));
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_2d_string(NULL, NULL, &out));
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_2d_string(h2, NULL, NULL));

    opts = histo_plot_default_options();
    opts.struct_size = 12345;
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_2d_string(h2, &opts, &out));

    opts = histo_plot_default_options();
    opts.num_annotations = 2;
    opts.annotations = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_2d_string(h2, &opts, &out));

    histo2d_destroy(h2);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_plot_defaults_and_styles);
    RUN_TEST(test_plot_1d_styles_and_options);
    RUN_TEST(test_plot_1d_annotations_and_modes);
    RUN_TEST(test_plot_2d_and_errors);
    return UNITY_END();
}
