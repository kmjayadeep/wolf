#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <events/hdr.hpp>
#include <sessions/handlers.hpp>

using Catch::Matchers::ContainsSubstring;
using namespace wolf::core;

namespace {
constexpr auto SDR_CAPS = "video/x-raw(memory:DMABuf), drm-format={XR24:0x0200000000000001}";
constexpr auto HDR_CAPS = "video/x-raw(memory:DMABuf), drm-format={P010:0x0200000000000001}";
constexpr auto HDR_VULKAN_CAPS = "video/x-raw(memory:VulkanImage),format=P010_10LE";

events::StreamSession create_session(bool hdr_requested, const std::string &hdr_caps, int width, int height) {
  return {
      .display_mode = {width, height, 60},
      .app = std::make_shared<events::App>(events::App{.base = {},
                                                       .video_producer_buffer_caps = SDR_CAPS,
                                                       .start_virtual_compositor = true,
                                                       .runner = nullptr,
                                                       .hdr_producer_buffer_caps = hdr_caps,
                                                       .hdr_hevc_gst_pipeline = hdr_caps.empty() ? "" : "hdr-hevc"}),
      .hdr_requested = hdr_requested};
}

events::Lobby create_lobby(const std::string &caps) {
  return {.id = "lobby",
          .name = "lobby",
          .started_by_profile_id = "user",
          .multi_user = true,
          .stop_when_everyone_leaves = false,
          .video_producer_buffer_caps = caps,
          .video_width = 3840,
          .video_height = 2160};
}
} // namespace

TEST_CASE("HDR picks the tiled P010 formats of the VA encoder", "[HDR]") {
  REQUIRE(hdr::p010_dma_formats({"NV12:0x0200000000000001",
                                 "P010:0x0200000000000001",
                                 "P010",
                                 "P010:0x0000000000000000",
                                 "AR30:0x0200000000000001",
                                 "P010:0x0200000000000001",
                                 "P010:0x02 0000000000001",
                                 "P010:0x"}) == std::vector<std::string>{"P010:0x0200000000000001"});
  REQUIRE(hdr::p010_dma_formats({"NV12", "NV12:0x0200000000000001"}).empty());
}

TEST_CASE("HDR producers are recognised from their caps", "[HDR]") {
  REQUIRE(hdr::is_hdr_producer(HDR_CAPS));
  REQUIRE(hdr::is_hdr_producer(HDR_VULKAN_CAPS));
  REQUIRE_FALSE(hdr::is_hdr_producer(SDR_CAPS));
  REQUIRE_FALSE(hdr::is_hdr_producer("video/x-raw"));
}

TEST_CASE("A session is HDR when the client asks for it and the app supports it", "[HDR]") {
  auto hdr = create_session(true, HDR_CAPS, 3840, 2160);
  REQUIRE(events::is_hdr_session(hdr));
  REQUIRE(events::get_producer_buffer_caps(hdr) == HDR_CAPS);

  auto not_requested = create_session(false, HDR_CAPS, 3840, 2160);
  REQUIRE_FALSE(events::is_hdr_session(not_requested));
  REQUIRE(events::get_producer_buffer_caps(not_requested) == SDR_CAPS);

  auto not_supported = create_session(true, "", 3840, 2160);
  REQUIRE_FALSE(events::is_hdr_session(not_supported));
  REQUIRE(events::get_producer_buffer_caps(not_supported) == SDR_CAPS);
}

TEST_CASE("Only sessions that can encode a lobby can join it", "[HDR]") {
  auto hdr = create_session(true, HDR_CAPS, 3840, 2160);
  auto hdr_1080p = create_session(true, HDR_CAPS, 1920, 1080);
  auto sdr = create_session(false, HDR_CAPS, 3840, 2160);
  auto sdr_1080p = create_session(false, HDR_CAPS, 1920, 1080);

  REQUIRE_FALSE(sessions::video_mismatch(create_lobby(HDR_CAPS), hdr));
  REQUIRE_FALSE(sessions::video_mismatch(create_lobby(SDR_CAPS), sdr));
  REQUIRE_FALSE(sessions::video_mismatch(create_lobby(SDR_CAPS), sdr_1080p));
  // Vulkan scales on the GPU
  REQUIRE_FALSE(sessions::video_mismatch(create_lobby(HDR_VULKAN_CAPS), hdr_1080p));

  REQUIRE_THAT(sessions::video_mismatch(create_lobby(HDR_CAPS), sdr).value(), ContainsSubstring("enable HDR"));
  REQUIRE_THAT(sessions::video_mismatch(create_lobby(SDR_CAPS), hdr).value(), ContainsSubstring("disable HDR"));
  REQUIRE_THAT(sessions::video_mismatch(create_lobby(HDR_CAPS), hdr_1080p).value(), ContainsSubstring("3840x2160"));
}
