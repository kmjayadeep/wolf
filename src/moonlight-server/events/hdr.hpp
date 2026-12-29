#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

/**
 * HDR10 helpers.
 *
 * Wolf only ever asks the virtual compositor for P010 when the stream is HDR (SDR streams are RGB or NV12), so the
 * producer caps alone say whether a producer is HDR. That matters for lobbies: Wolf UI creates them with the producer
 * caps of the session that started it (WOLF_VIDEO_BUFFER_CAPS).
 */
namespace wolf::core::hdr {

inline bool is_hdr_producer(std::string_view producer_buffer_caps) {
  return producer_buffer_caps.find("P010") != std::string_view::npos;
}

/**
 * Picks the P010 formats out of the DRM formats accepted by a VA encoder.
 * Ex: ["NV12:0x0200000000042305", "P010:0x0200000000042305"] -> ["P010:0x0200000000042305"]
 *
 * LINEAR ("P010" or "P010:0x0000000000000000") is left out, the VA HEVC encoders fail to import it.
 */
inline std::vector<std::string> p010_dma_formats(const std::vector<std::string> &drm_formats) {
  constexpr std::string_view prefix = "P010:0x";
  std::vector<std::string> result;
  for (const auto &format : drm_formats) {
    if (!format.starts_with(prefix)) {
      continue;
    }
    auto modifier = std::string_view(format).substr(prefix.size());
    // Formats padded with spaces would need escaping in the pipeline string
    bool valid = !modifier.empty() &&
                 std::all_of(modifier.begin(), modifier.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
    bool linear = modifier.find_first_not_of('0') == std::string_view::npos;
    if (valid && !linear && std::find(result.begin(), result.end(), format) == result.end()) {
      result.push_back(format);
    }
  }
  return result;
}

} // namespace wolf::core::hdr
