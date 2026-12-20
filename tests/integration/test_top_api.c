/*
 * Integration tests for programmatic histo top TUI API (include/histo/top.h).
 */

#include "unity.h"
#include "histo/top.h"
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

void test_top_lifecycle_and_push_1d(void) {
    histo_top_options_t opts = histo_top_default_options();
    TEST_ASSERT_EQUAL_UINT32((uint32_t)sizeof(histo_top_options_t), opts.struct_size);
    opts.title = "Live API Monitor";
    opts.nbins = 10;
    opts.min_val = 0.0;
    opts.max_val = 10.0;

    histo_top_t *top = histo_top_create(&opts);
    TEST_ASSERT_NOT_NULL(top);
    TEST_ASSERT_FALSE(histo_top_is_running(top));

    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_push(top, 2.5, 1.0));
    double xs[3] = {1.0, 5.0, 8.0};
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_push_n(top, 3, xs, NULL));

    /* 2D push rejected on 1D session */
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_top_push_2d(top, 1.0, 1.0, 1.0));

    histo_t *snap = histo_create_uniform(10, 0.0, 10.0, HISTO_FLAG_TRACK_SUMW2);
    TEST_ASSERT_NOT_NULL(snap);
    histo_fill(snap, 4.0);
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_update_1d(top, snap));

    histo_top_stop(top);
    histo_destroy(snap);
    histo_top_destroy(top);
}

void test_top_lifecycle_and_push_2d(void) {
    histo_top_options_t opts = histo_top_default_options();
    opts.is_2d = true;
    opts.nbins = 6;
    opts.min_val = 0.0;
    opts.max_val = 6.0;

    histo_top_t *top = histo_top_create(&opts);
    TEST_ASSERT_NOT_NULL(top);

    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_push_2d(top, 1.5, 2.5, 1.0));
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_top_push(top, 1.5, 1.0));

    histo2d_t *snap2 = histo2d_create_uniform(6, 0.0, 6.0, 6, 0.0, 6.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(snap2);
    histo2d_fill(snap2, 2.0, 3.0);
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_update_2d(top, snap2));

    histo2d_destroy(snap2);
    histo_top_destroy(top);
}

void test_top_render_frames_headless(void) {
    histo_t *h = histo_create_uniform(10, 0.0, 100.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h);
    for (int i = 0; i < 50; ++i) {
        histo_fill(h, (double)(i * 2) + 0.5);
    }

    const histo_annotation_t anns[2] = {
        {"QPS", "99.1k"},
        {"SLA", "99.99%"}
    };

    histo_top_options_t opts = histo_top_default_options();
    opts.title = "Service Latency";
    opts.monochrome = true;
    opts.stats_mode = HISTO_STATS_REPLACE;
    opts.annotations = anns;
    opts.num_annotations = 2;

    char *frame_1d = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_render_frame_1d(h, &opts, 90, 24, &frame_1d));
    TEST_ASSERT_NOT_NULL(frame_1d);
    TEST_ASSERT_NOT_NULL(strstr(frame_1d, "Service Latency"));
    TEST_ASSERT_NOT_NULL(strstr(frame_1d, "QPS: 99.1k"));
    TEST_ASSERT_NOT_NULL(strstr(frame_1d, "SLA: 99.99%"));
    histo_free_buffer(frame_1d);

    /* Compact header + AUGMENT */
    opts.compact_header = true;
    opts.stats_mode = HISTO_STATS_AUGMENT;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_render_frame_1d(h, &opts, 100, 16, &frame_1d));
    TEST_ASSERT_NOT_NULL(strstr(frame_1d, "Mean:"));
    TEST_ASSERT_NOT_NULL(strstr(frame_1d, "QPS: 99.1k"));
    histo_free_buffer(frame_1d);

    /* 2D headless frame */
    histo2d_t *h2 = histo2d_create_uniform(5, 0.0, 5.0, 5, 0.0, 5.0, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h2);
    histo2d_fill(h2, 2.5, 2.5);
    opts.is_2d = true;
    opts.compact_header = false;
    char *frame_2d = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_render_frame_2d(h2, &opts, 90, 24, &frame_2d));
    TEST_ASSERT_NOT_NULL(frame_2d);
    TEST_ASSERT_NOT_NULL(strstr(frame_2d, "2D Heatmap"));
    histo_free_buffer(frame_2d);

    /* Error paths */
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_top_render_frame_1d(NULL, NULL, 80, 24, &frame_1d));
    TEST_ASSERT_EQUAL_INT(HISTO_ERR_INVALID_ARG, histo_top_render_frame_2d(h2, NULL, 80, 24, NULL));
    opts.struct_size = 999;
    TEST_ASSERT_NULL(histo_top_create(&opts));

    histo2d_destroy(h2);
    histo_destroy(h);
}

void test_top_render_2d_extreme_axis_bounds(void) {
    histo2d_t *h2 = histo2d_create_uniform(3, -1e20, 1e20, 3, -1e20, 1e20, HISTO_FLAG_NONE);
    TEST_ASSERT_NOT_NULL(h2);
    histo2d_fill(h2, 0.0, 0.0);
    histo_top_options_t opts = histo_top_default_options();
    opts.is_2d = true;
    opts.monochrome = true;
    char *frame = NULL;
    TEST_ASSERT_EQUAL_INT(HISTO_OK, histo_top_render_frame_2d(h2, &opts, 40, 12, &frame));
    TEST_ASSERT_NOT_NULL(frame);
    histo_free_buffer(frame);
    histo2d_destroy(h2);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_top_render_2d_extreme_axis_bounds);
    RUN_TEST(test_top_lifecycle_and_push_1d);
    RUN_TEST(test_top_lifecycle_and_push_2d);
    RUN_TEST(test_top_render_frames_headless);
    return UNITY_END();
}
