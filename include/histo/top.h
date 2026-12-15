/*
 * Programmatic C API for the interactive histo top TUI monitor.
 */

#ifndef LIBHISTO_TOP_H
#define LIBHISTO_TOP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "histo/types.h"
#include "histo/histo.h"
#include "histo/histo2d.h"
#include "histo/plot.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Opaque handle for an interactive TUI monitoring session.
 */
typedef struct histo_top histo_top_t;

/**
 * @brief Configuration options for interactive and headless histo top TUI sessions.
 *
 * Always initialize with histo_top_default_options() before modifying fields.
 */
typedef struct histo_top_options {
    uint32_t                  struct_size;     /**< ABI guard: sizeof(histo_top_options_t) */
    const char               *title;           /**< Optional window header title (NULL uses default) */
    histo_palette_t           palette;         /**< Color palette preset (default: VIRIDIS) */
    bool                      is_2d;           /**< Enable 2D bivariate heatmap mode */
    uint32_t                  nbins;           /**< Initial uniform bin count (default: 50) */
    double                    min_val;         /**< Initial lower range bound (default: 0.0) */
    double                    max_val;         /**< Initial upper range bound (default: 100.0) */
    bool                      auto_range;      /**< Automatically adjust range to live data bounds */
    bool                      show_kde;        /**< Overlay continuous KDE curve in 1D mode */
    bool                      show_fit;        /**< Overlay Gaussian curve fit in 1D mode */
    bool                      show_errors;     /**< Show per-bin uncertainty error bars */
    bool                      monochrome;      /**< Disable ANSI TrueColor escapes */
    bool                      compact_header;  /**< Use compact single-line header */
    int                       refresh_ms;      /**< Terminal refresh interval in milliseconds (default: 33) */
    size_t                    window_size;     /**< Rolling reservoir window size (0 = unlimited) */
    double                    decay_lambda;    /**< Exponential decay rate per second (0.0 = disabled) */
    histo_stats_mode_t        stats_mode;      /**< Summary statistics display mode */
    const histo_annotation_t *annotations;     /**< Optional custom key/value annotations */
    size_t                    num_annotations; /**< Number of elements in annotations array */
} histo_top_options_t;

/**
 * @brief Returns default TUI monitoring configuration options.
 *
 * @return Initialized histo_top_options_t structure.
 */
histo_top_options_t histo_top_default_options(void);

/**
 * @brief Creates a new programmatic histo top TUI session in push mode.
 *
 * @param[in] opts Configuration options (NULL uses histo_top_default_options()).
 * @return Pointer to initialized histo_top_t handle, or NULL on failure.
 */
histo_top_t* histo_top_create(const histo_top_options_t *opts);

/**
 * @brief Stops (if running) and destroys a histo top session handle.
 *
 * Safe to call with NULL.
 *
 * @param[in,out] top Session handle to destroy.
 */
void histo_top_destroy(histo_top_t *top);

/**
 * @brief Pushes a single 1D sample into a running or idle TUI session (thread-safe).
 *
 * @param[in,out] top    Session handle.
 * @param[in]     x      Sample coordinate.
 * @param[in]     weight Sample weight (use 1.0 for unweighted).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_push(histo_top_t *top, double x, double weight);

/**
 * @brief Pushes a batch of N 1D samples into a TUI session (thread-safe).
 *
 * @param[in,out] top     Session handle.
 * @param[in]     n       Number of samples.
 * @param[in]     x       Array of sample coordinates.
 * @param[in]     weights Optional array of weights (NULL for unit weights).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_push_n(histo_top_t *top, size_t n, const double *x, const double *weights);

/**
 * @brief Pushes a single 2D sample into a 2D TUI session (thread-safe).
 *
 * @param[in,out] top    Session handle (must be created with is_2d = true).
 * @param[in]     x      X sample coordinate.
 * @param[in]     y      Y sample coordinate.
 * @param[in]     weight Sample weight (use 1.0 for unweighted).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_push_2d(histo_top_t *top, double x, double y, double weight);

/**
 * @brief Replaces the live 1D histogram snapshot displayed by the TUI (thread-safe).
 *
 * @param[in,out] top      Session handle.
 * @param[in]     snapshot Source 1D histogram to clone into the live display.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_update_1d(histo_top_t *top, const histo_t *snapshot);

/**
 * @brief Replaces the live 2D histogram snapshot displayed by the TUI (thread-safe).
 *
 * @param[in,out] top      Session handle.
 * @param[in]     snapshot Source 2D histogram to clone into the live display.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_update_2d(histo_top_t *top, const histo2d_t *snapshot);

/**
 * @brief Enters terminal raw mode and runs the interactive TUI loop until quit/stop.
 *
 * Restores terminal state cleanly before returning.
 *
 * @param[in,out] top Session handle.
 * @return HISTO_OK on clean exit, or an error status code if terminal init fails.
 */
histo_status_t histo_top_run(histo_top_t *top);

/**
 * @brief Signals a running histo_top_run() loop to exit cleanly (thread-safe).
 *
 * @param[in,out] top Session handle.
 */
void histo_top_stop(histo_top_t *top);

/**
 * @brief Queries whether a TUI session is currently running its event loop.
 *
 * @param[in] top Session handle.
 * @return true if running, false otherwise.
 */
bool histo_top_is_running(const histo_top_t *top);

/**
 * @brief Opens the interactive TUI to inspect a static 1D histogram snapshot.
 *
 * Blocks until the user quits (e.g. pressing 'q' or Ctrl-C).
 *
 * @param[in] h    1D histogram handle to inspect.
 * @param[in] opts Optional TUI options (NULL uses defaults).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_view_1d(const histo_t *h, const histo_top_options_t *opts);

/**
 * @brief Opens the interactive TUI to inspect a static 2D histogram snapshot.
 *
 * Blocks until the user quits (e.g. pressing 'q' or Ctrl-C).
 *
 * @param[in] h    2D histogram handle to inspect.
 * @param[in] opts Optional TUI options (NULL uses defaults).
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_view_2d(const histo2d_t *h, const histo_top_options_t *opts);

/**
 * @brief Renders a single headless TUI frame for a 1D histogram without requiring a TTY.
 *
 * The returned string must be freed by the caller with histo_free_buffer().
 *
 * @param[in]  h       1D histogram handle.
 * @param[in]  opts    Optional TUI options (NULL uses defaults).
 * @param[in]  cols    Target terminal width in columns (<= 0 uses 80).
 * @param[in]  rows    Target terminal height in rows (<= 0 uses 24).
 * @param[out] out_str Pointer receiving the newly allocated rendered frame string.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_render_frame_1d(const histo_t *h, const histo_top_options_t *opts,
                                         int cols, int rows, char **out_str);

/**
 * @brief Renders a single headless TUI frame for a 2D histogram without requiring a TTY.
 *
 * The returned string must be freed by the caller with histo_free_buffer().
 *
 * @param[in]  h       2D histogram handle.
 * @param[in]  opts    Optional TUI options (NULL uses defaults).
 * @param[in]  cols    Target terminal width in columns (<= 0 uses 80).
 * @param[in]  rows    Target terminal height in rows (<= 0 uses 24).
 * @param[out] out_str Pointer receiving the newly allocated rendered frame string.
 * @return HISTO_OK on success, or an error status code.
 */
histo_status_t histo_top_render_frame_2d(const histo2d_t *h, const histo_top_options_t *opts,
                                         int cols, int rows, char **out_str);

#ifdef __cplusplus
}
#endif

#endif /* LIBHISTO_TOP_H */
