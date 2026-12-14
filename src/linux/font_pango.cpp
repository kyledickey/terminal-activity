// Linux grid font for the bundled axtui renderer.
#include "axtui/font.hpp"
#include "axtui/text.hpp"
#include <pango/pangocairo.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

namespace axtui {

struct Font::Impl {
  PangoContext* context = pango_font_map_create_context(pango_cairo_font_map_get_default());
  PangoLayout* layout = pango_layout_new(context);
  PangoFontDescription* font = pango_font_description_new();
  float advance, size, ascent, descent, spacing;
  std::string asked;
  std::unordered_map<std::string, Glyph> cache;
  std::map<int, std::unique_ptr<Font>> sizes;

  ~Impl() {
    pango_font_description_free(font);
    g_object_unref(layout);
    g_object_unref(context);
  }

  Glyph render(std::string_view cluster, int cols, bool bold) {
    pango_font_description_set_weight(font, bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_layout_set_font_description(layout, font);
    pango_layout_set_text(layout, cluster.data(), cluster.size());
    int width;
    pango_layout_get_pixel_size(layout, &width, nullptr);
    const double room = cols * advance;
    const double scale = width > room ? room / width : 1;
    Glyph out;
    out.left = -2;
    out.top = std::ceil(ascent) + 2;
    out.w = static_cast<int>(room) + 4;
    out.h = out.top + std::ceil(descent) + 2;
    auto* surface = cairo_image_surface_create(CAIRO_FORMAT_A8, out.w, out.h);
    auto* cr = cairo_create(surface);
    cairo_translate(cr, 2 + (room - width * scale) / 2,
                    out.top - scale * pango_layout_get_baseline(layout) / PANGO_SCALE);
    cairo_scale(cr, scale, scale);
    pango_cairo_show_layout(cr, layout);
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    const auto* pixels = cairo_image_surface_get_data(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    out.data.reserve(out.w * out.h);
    for (int y = 0; y < out.h; ++y)
      out.data.insert(out.data.end(), pixels + y * stride, pixels + y * stride + out.w);
    cairo_surface_destroy(surface);
    return out;
  }
};

Font::Font(const std::string& name, float advance, float spacing) : p_(new Impl) {
  p_->asked = name.empty() ? "monospace" : name;
  p_->advance = std::max(4.f, std::round(advance));
  p_->spacing = spacing;
  pango_font_description_set_family(p_->font, p_->asked.c_str());
  pango_font_description_set_absolute_size(p_->font, 100 * PANGO_SCALE);
  pango_layout_set_font_description(p_->layout, p_->font);
  pango_layout_set_text(p_->layout, "M", 1);
  int width, height;
  pango_layout_get_pixel_size(p_->layout, &width, nullptr);
  p_->size = 100 * p_->advance / std::max(1, width);
  pango_font_description_set_absolute_size(p_->font, p_->size * PANGO_SCALE);
  pango_layout_set_font_description(p_->layout, p_->font);
  pango_layout_get_pixel_size(p_->layout, nullptr, &height);
  p_->ascent = pango_layout_get_baseline(p_->layout) / float(PANGO_SCALE);
  p_->descent = height - p_->ascent;
}

std::string Font::name() const { return p_->asked; }

Font::~Font() = default;

Font& Font::scaled(float scale) {
  const int advance = static_cast<int>(std::clamp(std::round(p_->advance * scale), 4.f, 400.f));
  if (!(scale > 0) || advance == static_cast<int>(p_->advance)) return *this;
  auto& f = p_->sizes[advance];
  // Large text needs less space between its lines.
  if (!f) f = std::make_unique<Font>(p_->asked, static_cast<float>(advance), advance > p_->advance * 1.3f ? 1.3f : p_->spacing);
  return *f;
}

float Font::advance() const { return p_->advance; }
float Font::size() const { return p_->size; }
float Font::line_height() const { return std::round(p_->size * p_->spacing); }

const Glyph& Font::glyph(std::string_view cluster, int cols, bool bold) {
  std::string key(cluster);
  key.push_back(bold ? 'b' : 'r');
  auto it = p_->cache.find(key);
  if (it != p_->cache.end()) return it->second;
  if (p_->cache.size() > 4096) p_->cache.clear();  // keeps memory small with unusual text
  return p_->cache.emplace(std::move(key), p_->render(cluster, cols, bold)).first->second;
}

float Font::draw(Canvas& c, std::string_view s, float x, float y, Color color, bool bold) {
  const float start = x;
  const float text_h = p_->ascent + p_->descent;
  const int baseline = static_cast<int>(std::lround(y + (line_height() - text_h) / 2 + p_->ascent));
  for (size_t i = 0; i < s.size();) {
    Cluster cl = next_cluster(s, i);
    const float w = cl.cols * p_->advance;
    if (cl.bytes != " " && !c.clipped_out({x - 2, y, w + 4, line_height()}))
      c.glyph(glyph(cl.bytes, cl.cols, bold), static_cast<int>(std::lround(x)), baseline, color);
    x += w;
  }
  return x - start;
}

}  // namespace axtui
