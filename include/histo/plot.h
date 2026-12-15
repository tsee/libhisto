/*
 * Public C API for console histogram visualization and color palettes.
 */

#ifndef LIBHISTO_PLOT_H
#define LIBHISTO_PLOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "types.h"
#include "histo.h"
#include "histo2d.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Supported scientific and analytical colormap presets.
 */
typedef enum histo_palette {
    HISTO_PALETTE_VIRIDIS = 0, /**< Perceptually uniform blue -> teal -> green -> yellow (Default) */
    HISTO_PALETTE_PLASMA,      /**< Perceptually uniform purple -> magenta -> orange -> yellow */
    HISTO_PALETTE_INFERNO,     /**< High-contrast black -> red -> orange -> yellow */
    HISTO_PALETTE_MAGMA,       /**< Deep purple -> rose -> peach -> white */
    HISTO_PALETTE_TURBO,       /**< Smooth perceptual rainbow */
    HISTO_PALETTE_CIVIDIS,     /**< Colorblind-safe blue -> gray -> yellow */
    HISTO_PALETTE_GRAYSCALE,   /**< Linear monochrome luminance ramp */
    HISTO_PALETTE_RAINBOW,     /**< Classic spectral rainbow */
    HISTO_PALETTE_COUNT        /**< Total number of built-in palette presets */
} histo_palette_t;

/**
 * @brief Console rendering glyph style presets for 1D histograms.
 */
typedef enum histo_plot_style {
    HISTO_PLOT_STYLE_BLOCKS = 0,   /**< Unicode sub-character 1/8th precision horizontal bars (Default) */
    HISTO_PLOT_STYLE_ASCII = 1,    /**< Pure 7-bit ASCII '#' bar rendering */
    HISTO_PLOT_STYLE_SHADED = 2,   /**< Full-character Unicode block bars */
    HISTO_PLOT_STYLE_SPARKLINE = 3 /**< Compact single-line vertical sparkline */
} histo_plot_style_t;

/**
 * @brief Controls how statistical summary boxes are populated in rendered plots.
 */
typedef enum histo_stats_mode {
    HISTO_STATS_DEFAULT = 0, /**< Render built-in summary statistics (Default) */
    HISTO_STATS_NONE = 1,    /**< Suppress the statistics summary box */
    HISTO_STATS_AUGMENT = 2, /**< Render built-in statistics followed by custom annotations */
    HISTO_STATS_REPLACE = 3  /**< Replace built-in statistics with custom annotations only */
} histo_stats_mode_t;

/**
 * @brief Key-value annotation entry for augmenting or replacing plot statistics.
 */
typedef struct histo_annotation {
    const char *key;   /**< Statistic label (e.g. "p99.9", "QPS") */
    const char *value; /**< Pre-formatted statistic value (e.g. "42.1ms", "12.4k/s") */
} histo_annotation_t;

/**
 * @brief Configuration options for console 1D and 2D histogram plotting.
 *
 * Always initialize with histo_plot_default_options() before modifying fields.
 */
typedef struct histo_plot_options {
    uint32_t                  struct_size;     /**< ABI guard: sizeof(histo_plot_options_t) */
    int                       width;           /**< Target terminal width in columns (<= 0 uses 80) */
    histo_plot_style_t        style;           /**< Rendering style preset (default: BLOCKS) */
    histo_palette_t           palette;         /**< Color palette preset (default: VIRIDIS) */
    bool                      use_color;       /**< Emit ANSI 24-bit TrueColor escape sequences */
    bool                      log_scale;       /**< Use logarithmic scaling for bar lengths */
    bool                      show_errors;     /**< Render per-bin uncertainty error bars */
    const char               *title;           /**< Optional chart title (NULL for none) */
    histo_stats_mode_t        stats_mode;      /**< Summary statistics display mode */
    const histo_annotation_t *annotations;     /**< Optional array of custom key/value annotations */
    size_t                    num_annotations; /**< Number of elements in annotations array */
} histo_plot_options_t;

/**
 * @brief Parses a palette preset by name (case-insensitive).
 *
 * @param[in] name Palette name string (e.g. "viridis", "plasma", "turbo", "grayscale").
 * @return Recognized histo_palette_t preset, or HISTO_PALETTE_VIRIDIS if unrecognized.
 */
histo_palette_t histo_palette_from_name(const char *name);

/**
 * @brief Returns the canonical lowercase display name for a palette preset.
 *
 * @param[in] pal Palette preset enum.
 * @return Static null-terminated palette name string.
 */
const char* histo_palette_name(histo_palette_t pal);

/**
 * @brief Samples RGB color components (0-255) for a normalized fraction [0.0, 1.0].
 *
 * @param[in]  pal   Palette preset enum.
 * @param[in]  frac  Normalized value in [0.0, 1.0] (clamped if outside).
 * @param[out] out_r Red component (0-255).
 * @param[out] out_g Green component (0-255).
 * @param[out] out_b Blue component (0-255).
 */
void histo_palette_sample_rgb(histo_palette_t pal, double frac, int *out_r, int *out_g, int *out_b);

/**
 * @brief Formats an ANSI 24-bit TrueColor foreground color escape sequence.
 *
 * @param[in]  pal     Palette preset enum.
 * @param[in]  frac    Normalized value in [0.0, 1.0].
 * @param[out] buf     Output character buffer.
 * @param[in]  max_len Maximum buffer length in bytes.
 */
void histo_palette_sample_ansi_fg(histo_palette_t pal, double frac, char *buf, size_t max_len);

/**
 * @brief Formats an ANSI 24-bit TrueColor background color escape sequence.
 *
 * @param[in]  pal     Palette preset enum.
 * @param[in]  frac    Normalized value in [0.0, 1.0].
 * @param[out] buf     Output character buffer.
 * @param[in]  max_len Maximum buffer length in bytes.
 */
void histo_palette_sample_ansi_bg(histo_palette_t pal, double frac, char *buf, size_t max_len);

/**
 * @brief Parses a plot style preset by name (case-insensitive).
 *
 * Accepts "blocks", "unicode", "ascii", "shaded", and "sparkline".
 *
 * @param[in] name Style name string.
 * @return Recognized histo_plot_style_t preset, or HISTO_PLOT_STYLE_BLOCKS if unrecognized.
 */
histo_plot_style_t histo_plot_style_from_name(const char *name);

/**
 * @brief Returns default console plotting options.
 *
 * Defaults: width=80, style=BLOCKS, palette=VIRIDIS, use_color=false,
 * log_scale=false, show_errors=false, title=NULL, stats_mode=HISTO_STATS_DEFAULT.
 *
 * @return Initialized histo_plot_options_t structure.
 */
histo_plot_options_t histo_plot_default_options(void);

/**
 * @brief Renders a 1D histogram visualization directly to a FILE stream.
 *
 * @param[in] h    1D histogram handle.
 * @param[in] opts Plotting options (NULL uses histo_plot_default_options()).
 * @param[in] out  Destination FILE stream (e.g. stdout).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_1d(const histo_t *h, const histo_plot_options_t *opts, FILE *out);

/**
 * @brief Renders a 1D histogram visualization into a newly heap-allocated string.
 *
 * The returned string must be freed by the caller with histo_free_buffer().
 *
 * @param[in]  h       1D histogram handle.
 * @param[in]  opts    Plotting options (NULL uses histo_plot_default_options()).
 * @param[out] out_str Pointer receiving the null-terminated rendered string.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_1d_string(const histo_t *h, const histo_plot_options_t *opts, char **out_str);

/**
 * @brief Renders a 2D histogram heatmap visualization directly to a FILE stream.
 *
 * @param[in] h    2D histogram handle.
 * @param[in] opts Plotting options (NULL uses histo_plot_default_options()).
 * @param[in] out  Destination FILE stream (e.g. stdout).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_2d(const histo2d_t *h, const histo_plot_options_t *opts, FILE *out);

/**
 * @brief Renders a 2D histogram heatmap visualization into a newly heap-allocated string.
 *
 * The returned string must be freed by the caller with histo_free_buffer().
 *
 * @param[in]  h       2D histogram handle.
 * @param[in]  opts    Plotting options (NULL uses histo_plot_default_options()).
 * @param[out] out_str Pointer receiving the null-terminated rendered string.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_2d_string(const histo2d_t *h, const histo_plot_options_t *opts, char **out_str);

#ifdef __cplusplus
}
#endif

#endif /* LIBHISTO_PLOT_H */
