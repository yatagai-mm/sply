#pragma once
#include <charconv>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace sply {
using std::size_t;
using std::uint32_t;
using std::uint64_t;
using std::uint8_t;
struct metadata {
  uint64_t segment_id{}, frame_id{}, pts_us{};
  uint32_t duration_us{};
  bool valid() const noexcept {
    return duration_us && frame_id <= INT64_MAX &&
           pts_us <= uint64_t(INT64_MAX) - duration_us;
  }
};

namespace detail {
inline constexpr char format[] = "ply\nformat binary_little_endian 1.0\n";
inline constexpr char properties[] =
    "property float x\nproperty float y\nproperty float z\n"
    "property uchar red\nproperty uchar green\nproperty uchar blue\n";
inline constexpr char alpha[] = "property uchar alpha\n";
inline constexpr char end[] = "end_header\n";
} // namespace detail

// Input consists of packed float32 little-endian XYZ and uint8 RGBA records.
// Empty input is a valid timed sample. Invalid input returns an empty buffer.
inline std::vector<uint8_t> encode(metadata m, const uint8_t *rgba,
                                   size_t bytes) {
  if (!m.valid() || (bytes && !rgba) || bytes % 16 || bytes / 16 > UINT32_MAX ||
      bytes > SIZE_MAX - 512)
    return {};
  bool alpha = false;
  for (size_t i = 15; i < bytes; i += 16)
    if (rgba[i] != 255) {
      alpha = true;
      break;
    }
  const auto count = bytes / 16;
  std::string header = std::string(detail::format) + "comment segment_id " +
                       std::to_string(m.segment_id) + "\ncomment frame_id " +
                       std::to_string(m.frame_id) + "\ncomment pts_us " +
                       std::to_string(m.pts_us) + "\ncomment duration_us " +
                       std::to_string(m.duration_us) + "\nelement vertex " +
                       std::to_string(count) + "\n" + detail::properties +
                       (alpha ? detail::alpha : "") + detail::end;
  std::vector<uint8_t> out(header.size() + count * (alpha ? 16 : 15));
  std::memcpy(out.data(), header.data(), header.size());
  auto *dst = out.data() + header.size();
  if (alpha)
    std::memcpy(dst, rgba, bytes);
  else
    for (size_t i = 0; i < count; ++i)
      std::memcpy(dst + 15 * i, rgba + 16 * i, 15);
  return out;
}

// Zero-copy view. The caller keeps the encoded bytes alive.
struct view {
  metadata info{};
  uint32_t count{};
  size_t header_size{}, stride{};
  const uint8_t *vertices{};
  // Expand one vertex into packed little-endian XYZ + RGBA.
  bool read(uint32_t index, uint8_t (&point)[16]) const noexcept {
    if (index >= count)
      return false;
    std::memcpy(point, vertices + size_t(index) * stride, 15);
    point[15] = stride == 16 ? vertices[size_t(index) * stride + 15] : 255;
    return true;
  }
};

// Accept the streaming profile only. Bound numeric parsing before binary data.
inline bool decode(const uint8_t *data, size_t length, view &out) noexcept {
  out = {};
  if (!data || !length)
    return false;
  std::string_view rest(reinterpret_cast<const char *>(data), length);
  auto consume = [&](std::string_view prefix) {
    if (rest.substr(0, prefix.size()) != prefix)
      return false;
    rest.remove_prefix(prefix.size());
    return true;
  };
  auto field = [&](std::string_view key, auto &value) {
    if (!consume(key))
      return false;
    const auto end = rest.data() + (rest.size() < 21 ? rest.size() : 21);
    const auto r = std::from_chars(rest.data(), end, value);
    if (r.ec != std::errc{} || r.ptr == end || *r.ptr != '\n')
      return false;
    rest.remove_prefix(r.ptr - rest.data() + 1);
    return true;
  };
  view v;
  if (!consume(detail::format) ||
      !field("comment segment_id ", v.info.segment_id) ||
      !field("comment frame_id ", v.info.frame_id) ||
      !field("comment pts_us ", v.info.pts_us) ||
      !field("comment duration_us ", v.info.duration_us) || !v.info.valid() ||
      !field("element vertex ", v.count) || !consume(detail::properties))
    return false;
  v.stride = consume(detail::alpha) ? 16 : 15;
  if (!consume(detail::end) || rest.size() != uint64_t(v.count) * v.stride)
    return false;
  v.header_size = length - rest.size();
  v.vertices = data + v.header_size;
  out = v;
  return true;
}
} // namespace sply
