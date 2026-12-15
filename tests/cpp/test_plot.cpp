// Unit tests for modern C++17 console plotting wrapper (histo/plot.hpp).

#include "histo/plot.hpp"
#include "histo/histogram.hpp"
#include "histo/histogram2d.hpp"
#include "test_framework.hpp"

using namespace libhisto;

HISTO_TEST(PlotTest, Render1DAndAnnotations) {
  Histogram h(5, 0.0, 10.0);
  h.Fill(1.0);
  h.Fill(3.0);
  h.Fill(5.0);

  PlotOptions opts;
  opts.title = "C++ Plot";
  opts.style = PlotStyle::kAscii;
  opts.stats_mode = StatsMode::kAugment;
  opts.annotations = {{"p99.9", "42.1ms"}, {"QPS", "12k"}};

  auto res = Plot(h, opts);
  EXPECT_TRUE(res.ok());
  EXPECT_TRUE(res->find("C++ Plot") != std::string::npos);
  EXPECT_TRUE(res->find("p99.9: 42.1ms") != std::string::npos);

  auto spk = Sparkline(h);
  EXPECT_TRUE(spk.ok());
  EXPECT_TRUE(!spk->empty());
}

HISTO_TEST(PlotTest, Render2DHeatmap) {
  Histogram2D h2(4, 0.0, 4.0, 4, 0.0, 4.0);
  h2.Fill(1.0, 2.0);
  h2.Fill(2.0, 3.0);

  PlotOptions opts;
  opts.title = "C++ 2D";
  opts.palette = Palette::kTurbo;
  opts.format = PlotFormat::kTerminal;
  opts.height = 0;
  opts.x_label = "X";
  opts.y_label = "Y";
  auto res = Plot(h2, opts);
  EXPECT_TRUE(res.ok());
  EXPECT_TRUE(res->find("C++ 2D") != std::string::npos);

  auto buf2d = PlotBuffer(h2, opts);
  EXPECT_TRUE(buf2d.ok());
  EXPECT_EQ(buf2d->size(), res->size());

  Histogram h1(4, 0.0, 4.0);
  h1.Fill(1.0);
  auto buf1d = PlotBuffer(h1, opts);
  EXPECT_TRUE(buf1d.ok());
  EXPECT_TRUE(!buf1d->empty());
}
