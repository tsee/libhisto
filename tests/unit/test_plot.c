/*
 * Unit tests for core C console plotting, palettes, and custom annotations.
 */

#include "unity.h"
#include "histo/histo.h"
#include "histo/histo2d.h"
#include "histo/plot.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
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

typedef struct {
    char  *data;
    size_t len;
    histo_status_t status_to_return;
} test_sink_ctx_t;

static histo_status_t test_sink_write(const void *data, size_t len, void *user_data) {
    test_sink_ctx_t *ctx = (test_sink_ctx_t *)user_data;
    if (ctx->status_to_return != HISTO_OK) {
        return ctx->status_to_return;
    }
    ctx->data = (char *)malloc(len + 1);
    if (!ctx->data) return HISTO_ERR_NOMEM;
    memcpy(ctx->data, data, len);
    ctx->data[len] = '\0';
    ctx->len = len;
    return HISTO_OK;
}

void test_plot_buffer_sink_and_abi_extensibility(void) {
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_FORMAT_TERMINAL, histo_plot_format_from_name(NULL));
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_FORMAT_TERMINAL, histo_plot_format_from_name("terminal"));
    TEST_ASSERT_EQUAL_INT(HISTO_PLOT_FORMAT_TERMINAL, histo_plot_format_from_name("ANSI"));
    TEST_ASSERT_EQUAL_STRING("terminal", histo_plot_format_name(HISTO_PLOT_FORMAT_TERMINAL));
    TEST_ASSERT_EQUAL_STRING("unknown", histo_plot_format_name((histo_plot_format_t)99));
    TEST_ASSERT_TRUE(histo_plot_format_is_supported(HISTO_PLOT_FORMAT_TERMINAL));
    TEST_ASSERT_FALSE(histo_plot_format_is_supported((histo_plot_format_t)99));

    histo_t *h = histo_create_uniform(4, 0.0, 4.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill(h, 1.0);
    histo_fill(h, 2.0);

    histo_plot_options_t opts = histo_plot_default_options();
    opts.title = "Buffer Test";
    opts.x_label = "X";
    opts.y_label = "Count";
    opts.height = 24;

    uint8_t *buf = NULL;
    size_t len = 0;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_buffer(h, &opts, &buf, &len));
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_TRUE(len > 0);
    TEST_ASSERT_EQUAL_UINT((unsigned int)strlen((const char *)buf), (unsigned int)len);
    TEST_ASSERT_EQUAL_INT('\0', buf[len]);

    /* Sink produces byte-identical output */
    test_sink_ctx_t sink = {NULL, 0, HISTO_OK};
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_to_sink(h, &opts, test_sink_write, &sink));
    TEST_ASSERT_EQUAL_UINT((unsigned int)len, (unsigned int)sink.len);
    TEST_ASSERT_EQUAL_MEMORY(buf, sink.data, len);
    free(sink.data);
    histo_free_buffer(buf);

    /* Sink propagates callback error */
    test_sink_ctx_t err_sink = {NULL, 0, HISTO_ERR_NOMEM};
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_NOMEM, histo_plot_1d_to_sink(h, &opts, test_sink_write, &err_sink));

    /* NULL checks */
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_buffer(NULL, NULL, &buf, &len));
    TEST_ASSERT_NULL(buf);
    TEST_ASSERT_EQUAL_UINT(0U, (unsigned int)len);
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_buffer(h, NULL, NULL, &len));
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_to_sink(h, NULL, NULL, NULL));

    /* Unsupported format rejected */
    opts = histo_plot_default_options();
    opts.format = (histo_plot_format_t)99;
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_buffer(h, &opts, &buf, &len));

    /* Prefix struct_size ABI compatibility: older caller struct smaller than current */
    opts = histo_plot_default_options();
    opts.struct_size = (uint32_t)offsetof(histo_plot_options_t, format);
    opts.format = (histo_plot_format_t)99; /* Outside prefix -> ignored, defaults to TERMINAL */
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_buffer(h, &opts, &buf, &len));
    TEST_ASSERT_NOT_NULL(buf);
    histo_free_buffer(buf);

    /* Too-small or too-large struct_size rejected */
    opts.struct_size = 1;
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_buffer(h, &opts, &buf, &len));
    opts.struct_size = 6; /* mid-field size is not an ABI milestone */
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_buffer(h, &opts, &buf, &len));
    opts.struct_size = (uint32_t)(sizeof(histo_plot_options_t) + 8);
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_1d_buffer(h, &opts, &buf, &len));

    /* 2D buffer and sink */
    histo2d_t *h2 = histo2d_create_uniform(3, 0.0, 3.0, 3, 0.0, 3.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h2);
    histo2d_fill(h2, 1.5, 1.5);
    opts = histo_plot_default_options();
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_2d_buffer(h2, &opts, &buf, &len));
    TEST_ASSERT_NOT_NULL(buf);
    TEST_ASSERT_TRUE(len > 0);
    TEST_ASSERT_EQUAL_INT('\0', buf[len]);

    test_sink_ctx_t sink2d = {NULL, 0, HISTO_OK};
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_2d_to_sink(h2, &opts, test_sink_write, &sink2d));
    TEST_ASSERT_EQUAL_UINT((unsigned int)len, (unsigned int)sink2d.len);
    TEST_ASSERT_EQUAL_MEMORY(buf, sink2d.data, len);
    free(sink2d.data);
    histo_free_buffer(buf);
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_plot_2d_to_sink(h2, NULL, NULL, NULL));

    histo2d_destroy(h2);
    histo_destroy(h);
}

static void assert_pure_ascii_no_esc(const char *s) {
    TEST_ASSERT_NOT_NULL(s);
    for (size_t i = 0; s[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)s[i];
        TEST_ASSERT_TRUE_MESSAGE(c < 0x80, "Expected pure 7-bit ASCII without UTF-8 bytes");
        TEST_ASSERT_TRUE_MESSAGE(c != 0x1b, "Expected no ANSI ESC sequences when use_color is false");
    }
}

void test_plot_ascii_and_non_ansi_hygiene(void) {
    histo_t *h = histo_create_uniform(5, 0.0, 10.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill(h, 1.5);
    histo_fill(h, 5.5);
    histo_fill(h, 8.5);

    const histo_annotation_t anns[2] = {{"p99", "42ms"}, {"QPS", "10k"}};
    histo_plot_options_t opts = histo_plot_default_options();
    opts.style = HISTO_PLOT_STYLE_ASCII;
    opts.use_color = false;
    opts.show_errors = true;
    opts.title = "Strict ASCII 1D";
    opts.stats_mode = HISTO_STATS_AUGMENT;
    opts.annotations = anns;
    opts.num_annotations = 2;

    char *out = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    assert_pure_ascii_no_esc(out);
    TEST_ASSERT_NOT_NULL(strstr(out, "Strict ASCII 1D"));
    histo_free_buffer(out);

    /* Non-color title with BLOCKS style also emits zero ESC sequences */
    opts.style = HISTO_PLOT_STYLE_BLOCKS;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NULL(strchr(out, '\033'));
    histo_free_buffer(out);

    /* Color enabled emits bold title */
    opts.use_color = true;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "\033[1mStrict ASCII 1D\033[0m"));
    histo_free_buffer(out);

    /* 2D strict ASCII + non-ANSI */
    histo2d_t *h2 = histo2d_create_uniform(3, 0.0, 3.0, 3, 0.0, 3.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h2);
    histo2d_fill(h2, 1.5, 1.5);

    opts = histo_plot_default_options();
    opts.style = HISTO_PLOT_STYLE_ASCII;
    opts.use_color = false;
    opts.title = "Strict ASCII 2D";
    opts.stats_mode = HISTO_STATS_AUGMENT;
    opts.annotations = anns;
    opts.num_annotations = 2;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_2d_string(h2, &opts, &out));
    assert_pure_ascii_no_esc(out);
    TEST_ASSERT_NOT_NULL(strstr(out, "Strict ASCII 2D"));
    histo_free_buffer(out);

    histo2d_destroy(h2);
    histo_destroy(h);
}

void test_plot_infinite_and_nan_bins_are_safe(void) {
    histo_t *h = histo_create_uniform(4, 0.0, 4.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill_w(h, 0.5, INFINITY);
    histo_fill_w(h, 1.5, 5.0);
    histo_plot_options_t opts = histo_plot_default_options();
    char *out = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(out);
    histo_free_buffer(out);
    opts.style = HISTO_PLOT_STYLE_SPARKLINE;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    histo_free_buffer(out);
    histo_destroy(h);

    histo2d_t *h2 = histo2d_create_uniform(3, 0.0, 3.0, 3, 0.0, 3.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h2);
    histo2d_fill_w(h2, 1.5, 1.5, INFINITY);
    opts = histo_plot_default_options();
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_2d_string(h2, &opts, &out));
    histo_free_buffer(out);
    histo2d_destroy(h2);
}

void test_plot_sparkline_lowest_level_is_visible(void) {
    histo_t *h = histo_create_uniform(2, 0.0, 2.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill_w(h, 0.5, 1.0);
    histo_fill_w(h, 1.5, 1000.0);
    histo_plot_options_t opts = histo_plot_default_options();
    opts.style = HISTO_PLOT_STYLE_SPARKLINE;
    opts.stats_mode = HISTO_STATS_NONE;
    char *out = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "\xe2\x96\x81"));
    histo_free_buffer(out);
    histo_destroy(h);
}

void test_plot_2d_log_scale_changes_density(void) {
    histo2d_t *h2 = histo2d_create_uniform(2, 0.0, 2.0, 1, 0.0, 1.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h2);
    histo2d_fill_w(h2, 0.5, 0.5, 100.0);
    histo2d_fill_w(h2, 1.5, 0.5, 1000.0);
    histo_plot_options_t opts = histo_plot_default_options();
    opts.stats_mode = HISTO_STATS_NONE;
    char *lin = NULL, *lg = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_2d_string(h2, &opts, &lin));
    opts.log_scale = true;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_2d_string(h2, &opts, &lg));
    TEST_ASSERT_TRUE(strcmp(lin, lg) != 0);
    histo_free_buffer(lin);
    histo_free_buffer(lg);
    histo2d_destroy(h2);
}

void test_plot_file_write_failure_is_reported(void) {
    histo_t *h = histo_create_uniform(2, 0.0, 2.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill(h, 0.5);
    FILE *ro = fopen("/dev/null", "r"); /* read-only stream: writes fail */
    if (ro) {
        TEST_ASSERT_EQUAL_INT(HISTO_ERR_SERIALIZATION, histo_plot_1d(h, NULL, ro));
        fclose(ro);
    }
    histo_destroy(h);
}

void test_plot_stats_box_long_annotation_is_truncated_safely(void) {
    histo_t *h = histo_create_uniform(3, 0.0, 3.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    histo_fill(h, 1.0);
    char longval[1500];
    memset(longval, 'x', sizeof(longval) - 1);
    longval[sizeof(longval) - 1] = '\0';
    const histo_annotation_t anns[3] = {{"big", longval}, {"k2", "v2"}, {"k3", "v3"}};
    histo_plot_options_t opts = histo_plot_default_options();
    opts.stats_mode = HISTO_STATS_REPLACE;
    opts.annotations = anns;
    opts.num_annotations = 3;
    char *out = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_plot_1d_string(h, &opts, &out));
    TEST_ASSERT_NOT_NULL(strstr(out, "k2: v2"));
    histo_free_buffer(out);
    histo_destroy(h);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_plot_stats_box_long_annotation_is_truncated_safely);
    RUN_TEST(test_plot_file_write_failure_is_reported);
    RUN_TEST(test_plot_2d_log_scale_changes_density);
    RUN_TEST(test_plot_sparkline_lowest_level_is_visible);
    RUN_TEST(test_plot_infinite_and_nan_bins_are_safe);
    RUN_TEST(test_plot_defaults_and_styles);
    RUN_TEST(test_plot_1d_styles_and_options);
    RUN_TEST(test_plot_1d_annotations_and_modes);
    RUN_TEST(test_plot_2d_and_errors);
    RUN_TEST(test_plot_buffer_sink_and_abi_extensibility);
    RUN_TEST(test_plot_ascii_and_non_ansi_hygiene);
    return UNITY_END();
}
