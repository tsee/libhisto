// Modern C++17 console visualization wrapper for libhisto.
// Compliant with Google C++ style guide with zero exception overhead.

#ifndef LIBHISTO_PLOT_HPP
#define LIBHISTO_PLOT_HPP

#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

#include "histo/histogram.hpp"
#include "histo/histogram2d.hpp"
#include "histo/histogram2d_view.hpp"
#include "histo/histogram_view.hpp"
#include "histo/plot.h"
#include "histo/status.hpp"

namespace libhisto {

/**
 * @brief Console rendering style presets for 1D histograms.
 */
enum class PlotStyle {
  kBlocks = HISTO_PLOT_STYLE_BLOCKS,
  kAscii = HISTO_PLOT_STYLE_ASCII,
  kShaded = HISTO_PLOT_STYLE_SHADED,
  kSparkline = HISTO_PLOT_STYLE_SPARKLINE,
};

/**
 * @brief Scientific and analytical colormap presets.
 */
enum class Palette {
  kViridis = HISTO_PALETTE_VIRIDIS,
  kPlasma = HISTO_PALETTE_PLASMA,
  kInferno = HISTO_PALETTE_INFERNO,
  kMagma = HISTO_PALETTE_MAGMA,
  kTurbo = HISTO_PALETTE_TURBO,
  kCividis = HISTO_PALETTE_CIVIDIS,
  kGrayscale = HISTO_PALETTE_GRAYSCALE,
  kRainbow = HISTO_PALETTE_RAINBOW,
};

/**
 * @brief Supported rendering output target formats.
 */
enum class PlotFormat : int {
  kTerminal = HISTO_PLOT_FORMAT_TERMINAL,
};

/**
 * @brief Summary statistics box display mode.
 */
enum class StatsMode {
  kDefault = HISTO_STATS_DEFAULT,
  kNone = HISTO_STATS_NONE,
  kAugment = HISTO_STATS_AUGMENT,
  kReplace = HISTO_STATS_REPLACE,
};

/**
 * @brief Key-value annotation entry for plot statistics.
 */
struct Annotation {
  std::string key;
  std::string value;
};

/**
 * @brief Configuration options for C++ console plotting.
 */
struct PlotOptions {
  int width = 80;
  PlotStyle style = PlotStyle::kBlocks;
  Palette palette = Palette::kViridis;
  bool use_color = false;
  bool log_scale = false;
  bool show_errors = false;
  std::string title;
  StatsMode stats_mode = StatsMode::kDefault;
  std::vector<Annotation> annotations;
  PlotFormat format = PlotFormat::kTerminal;
  int height = 0;
  std::string x_label;
  std::string y_label;
};

namespace detail {

inline histo_plot_options_t ToCPlotOptions(
    const PlotOptions& opts,
    std::vector<histo_annotation_t>* c_anns) {
  histo_plot_options_t c_opts = histo_plot_default_options();
  c_opts.width = opts.width;
  c_opts.style = static_cast<histo_plot_style_t>(opts.style);
  c_opts.palette = static_cast<histo_palette_t>(opts.palette);
  c_opts.use_color = opts.use_color;
  c_opts.log_scale = opts.log_scale;
  c_opts.show_errors = opts.show_errors;
  c_opts.title = opts.title.empty() ? nullptr : opts.title.c_str();
  c_opts.stats_mode = static_cast<histo_stats_mode_t>(opts.stats_mode);
  c_opts.format = static_cast<histo_plot_format_t>(opts.format);
  c_opts.height = opts.height;
  c_opts.x_label = opts.x_label.empty() ? nullptr : opts.x_label.c_str();
  c_opts.y_label = opts.y_label.empty() ? nullptr : opts.y_label.c_str();

  c_anns->clear();
  if (!opts.annotations.empty()) {
    c_anns->reserve(opts.annotations.size());
    for (const auto& ann : opts.annotations) {
      histo_annotation_t c_ann;
      c_ann.key = ann.key.c_str();
      c_ann.value = ann.value.c_str();
      c_anns->push_back(c_ann);
    }
    c_opts.annotations = c_anns->data();
    c_opts.num_annotations = c_anns->size();
  }
  return c_opts;
}

struct BufferGuard {
  void* ptr = nullptr;
  explicit BufferGuard(void* p) noexcept : ptr(p) {}
  ~BufferGuard() noexcept {
    if (ptr) histo_free_buffer(ptr);
  }
  BufferGuard(const BufferGuard&) = delete;
  BufferGuard& operator=(const BufferGuard&) = delete;
};

}  // namespace detail

/**
 * @brief Renders a 1D HistogramView as a console string.
 */
inline Result<std::string> Plot(const HistogramView& h,
                                const PlotOptions& opts = {}) noexcept {
  if (!h.is_valid()) {
    return Status(StatusCode::kInvalidArgument);
  }
#if defined(__cpp_exceptions)
  try {
#endif
    std::vector<histo_annotation_t> c_anns;
    histo_plot_options_t c_opts = detail::ToCPlotOptions(opts, &c_anns);
    char* out = nullptr;
    histo_status_t st = histo_plot_1d_string(h.c_handle(), &c_opts, &out);
    if (st != HISTO_OK || !out) {
      return Status(st);
    }
    detail::BufferGuard guard(out);
    return std::string(out);
#if defined(__cpp_exceptions)
  } catch (const std::bad_alloc&) {
    return Status(StatusCode::kOutOfMemory);
  }
#endif
}

/**
 * @brief Renders an owning 1D Histogram as a console string.
 */
inline Result<std::string> Plot(const Histogram& h,
                                const PlotOptions& opts = {}) noexcept {
  return Plot(h.view(), opts);
}

/**
 * @brief Renders a 2D Histogram2DView heatmap as a console string.
 */
inline Result<std::string> Plot(const Histogram2DView& h,
                                const PlotOptions& opts = {}) noexcept {
  if (!h.is_valid()) {
    return Status(StatusCode::kInvalidArgument);
  }
#if defined(__cpp_exceptions)
  try {
#endif
    std::vector<histo_annotation_t> c_anns;
    histo_plot_options_t c_opts = detail::ToCPlotOptions(opts, &c_anns);
    char* out = nullptr;
    histo_status_t st = histo_plot_2d_string(h.c_handle(), &c_opts, &out);
    if (st != HISTO_OK || !out) {
      return Status(st);
    }
    detail::BufferGuard guard(out);
    return std::string(out);
#if defined(__cpp_exceptions)
  } catch (const std::bad_alloc&) {
    return Status(StatusCode::kOutOfMemory);
  }
#endif
}

/**
 * @brief Renders an owning 2D Histogram2D heatmap as a console string.
 */
inline Result<std::string> Plot(const Histogram2D& h,
                                const PlotOptions& opts = {}) noexcept {
  return Plot(h.view(), opts);
}

/**
 * @brief Renders a compact single-line sparkline for a 1D HistogramView.
 */
inline Result<std::string> Sparkline(const HistogramView& h,
                                     bool use_color = false) noexcept {
  PlotOptions opts;
  opts.style = PlotStyle::kSparkline;
  opts.use_color = use_color;
  return Plot(h, opts);
}

/**
 * @brief Renders a compact single-line sparkline for an owning 1D Histogram.
 */
inline Result<std::string> Sparkline(const Histogram& h,
                                     bool use_color = false) noexcept {
  return Sparkline(h.view(), use_color);
}

/**
 * @brief Renders a 1D HistogramView into a binary-safe byte vector.
 */
inline Result<std::vector<uint8_t>> PlotBuffer(
    const HistogramView& h, const PlotOptions& opts = {}) noexcept {
  if (!h.is_valid()) {
    return Status(StatusCode::kInvalidArgument);
  }
#if defined(__cpp_exceptions)
  try {
#endif
    std::vector<histo_annotation_t> c_anns;
    histo_plot_options_t c_opts = detail::ToCPlotOptions(opts, &c_anns);
    uint8_t* buf = nullptr;
    size_t len = 0;
    histo_status_t st = histo_plot_1d_buffer(h.c_handle(), &c_opts, &buf, &len);
    if (st != HISTO_OK || !buf) {
      return Status(st);
    }
    detail::BufferGuard guard(buf);
    return std::vector<uint8_t>(buf, buf + len);
#if defined(__cpp_exceptions)
  } catch (const std::bad_alloc&) {
    return Status(StatusCode::kOutOfMemory);
  }
#endif
}

/**
 * @brief Renders an owning 1D Histogram into a binary-safe byte vector.
 */
inline Result<std::vector<uint8_t>> PlotBuffer(
    const Histogram& h, const PlotOptions& opts = {}) noexcept {
  return PlotBuffer(h.view(), opts);
}

/**
 * @brief Renders a 2D Histogram2DView into a binary-safe byte vector.
 */
inline Result<std::vector<uint8_t>> PlotBuffer(
    const Histogram2DView& h, const PlotOptions& opts = {}) noexcept {
  if (!h.is_valid()) {
    return Status(StatusCode::kInvalidArgument);
  }
#if defined(__cpp_exceptions)
  try {
#endif
    std::vector<histo_annotation_t> c_anns;
    histo_plot_options_t c_opts = detail::ToCPlotOptions(opts, &c_anns);
    uint8_t* buf = nullptr;
    size_t len = 0;
    histo_status_t st = histo_plot_2d_buffer(h.c_handle(), &c_opts, &buf, &len);
    if (st != HISTO_OK || !buf) {
      return Status(st);
    }
    detail::BufferGuard guard(buf);
    return std::vector<uint8_t>(buf, buf + len);
#if defined(__cpp_exceptions)
  } catch (const std::bad_alloc&) {
    return Status(StatusCode::kOutOfMemory);
  }
#endif
}

/**
 * @brief Renders an owning 2D Histogram2D into a binary-safe byte vector.
 */
inline Result<std::vector<uint8_t>> PlotBuffer(
    const Histogram2D& h, const PlotOptions& opts = {}) noexcept {
  return PlotBuffer(h.view(), opts);
}

}  // namespace libhisto

#endif  // LIBHISTO_PLOT_HPP
