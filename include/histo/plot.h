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
 * @brief Supported rendering output target formats.
 */
typedef enum histo_plot_format {
    HISTO_PLOT_FORMAT_TERMINAL = 0 /**< ANSI/Unicode/ASCII console text (Default) */
} histo_plot_format_t;

/**
 * @brief Streaming output write callback for target-agnostic rendering.
 *
 * @param[in] data      Pointer to rendered bytes chunk.
 * @param[in] len       Number of bytes in chunk.
 * @param[in] user_data Opaque user context pointer.
 * @return HISTO_OK to continue, or an error status code to abort rendering.
 */
typedef histo_status_t (*histo_plot_write_fn)(const void *data, size_t len, void *user_data);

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
    int                       width;           /**< Target width: terminal columns for TERMINAL or pixels for image/vector targets (<= 0 uses format default) */
    histo_plot_style_t        style;           /**< Rendering style preset (default: BLOCKS) */
    histo_palette_t           palette;         /**< Color palette preset (default: VIRIDIS) */
    bool                      use_color;       /**< Emit ANSI 24-bit TrueColor escape sequences */
    bool                      log_scale;       /**< Use logarithmic scaling for bar lengths */
    bool                      show_errors;     /**< Render per-bin uncertainty error bars */
    const char               *title;           /**< Optional chart title (NULL for none) */
    histo_stats_mode_t        stats_mode;      /**< Summary statistics display mode */
    const histo_annotation_t *annotations;     /**< Optional array of custom key/value annotations */
    size_t                    num_annotations; /**< Number of elements in annotations array */
    histo_plot_format_t       format;          /**< Output target format (default: HISTO_PLOT_FORMAT_TERMINAL) */
    int                       height;          /**< Reserved for future backends (rows/pixels; <= 0 uses auto height; currently unused by TERMINAL) */
    const char               *x_label;         /**< Reserved for future backends: optional X-axis label (NULL for none; currently unused by TERMINAL) */
    const char               *y_label;         /**< Reserved for future backends: optional Y-axis label (NULL for none; currently unused by TERMINAL) */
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
 * @brief Parses an output format preset by name (case-insensitive).
 *
 * Accepts "terminal", "ansi", "console", and "text".
 *
 * @param[in] name Format name string.
 * @return Recognized histo_plot_format_t preset, or HISTO_PLOT_FORMAT_TERMINAL if unrecognized.
 */
histo_plot_format_t histo_plot_format_from_name(const char *name);

/**
 * @brief Returns the canonical lowercase name for an output format preset.
 *
 * @param[in] fmt Output format preset enum.
 * @return Static null-terminated format name string.
 */
const char* histo_plot_format_name(histo_plot_format_t fmt);

/**
 * @brief Returns true if the given output format is supported by this build.
 *
 * @param[in] fmt Output format preset enum.
 * @return true if supported, false otherwise.
 */
bool histo_plot_format_is_supported(histo_plot_format_t fmt);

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

/**
 * @brief Renders a 1D histogram visualization into a newly heap-allocated byte buffer.
 *
 * Binary-safe alternative to histo_plot_1d_string() for future binary targets
 * (e.g. PNG, WebP, RGBA). Allocates via libhisto's allocator (caller must free
 * with histo_free_buffer()). Sets *out_buf = NULL and *out_len = 0 on error.
 * For text formats, guarantees a trailing NUL byte at (*out_buf)[*out_len].
 *
 * @param[in]  h       1D histogram handle.
 * @param[in]  opts    Plotting options (NULL uses histo_plot_default_options()).
 * @param[out] out_buf Pointer receiving the heap-allocated byte buffer.
 * @param[out] out_len Pointer receiving the payload byte length (excluding trailing NUL).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_1d_buffer(const histo_t *h, const histo_plot_options_t *opts,
                                    uint8_t **out_buf, size_t *out_len);

/**
 * @brief Renders a 2D histogram heatmap visualization into a newly heap-allocated byte buffer.
 *
 * Binary-safe alternative to histo_plot_2d_string() for future binary targets.
 * Allocates via libhisto's allocator (caller must free with histo_free_buffer()).
 * Sets *out_buf = NULL and *out_len = 0 on error. For text formats, guarantees
 * a trailing NUL byte at (*out_buf)[*out_len].
 *
 * @param[in]  h       2D histogram handle.
 * @param[in]  opts    Plotting options (NULL uses histo_plot_default_options()).
 * @param[out] out_buf Pointer receiving the heap-allocated byte buffer.
 * @param[out] out_len Pointer receiving the payload byte length (excluding trailing NUL).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_2d_buffer(const histo2d_t *h, const histo_plot_options_t *opts,
                                    uint8_t **out_buf, size_t *out_len);

/**
 * @brief Renders a 1D histogram visualization to a streaming write callback.
 *
 * @param[in] h         1D histogram handle.
 * @param[in] opts      Plotting options (NULL uses histo_plot_default_options()).
 * @param[in] write_fn  Streaming write callback.
 * @param[in] user_data Opaque user context passed to write_fn.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_1d_to_sink(const histo_t *h, const histo_plot_options_t *opts,
                                     histo_plot_write_fn write_fn, void *user_data);

/**
 * @brief Renders a 2D histogram heatmap visualization to a streaming write callback.
 *
 * @param[in] h         2D histogram handle.
 * @param[in] opts      Plotting options (NULL uses histo_plot_default_options()).
 * @param[in] write_fn  Streaming write callback.
 * @param[in] user_data Opaque user context passed to write_fn.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_plot_2d_to_sink(const histo2d_t *h, const histo_plot_options_t *opts,
                                     histo_plot_write_fn write_fn, void *user_data);

#ifdef __cplusplus
}
#endif

#endif /* LIBHISTO_PLOT_H */
