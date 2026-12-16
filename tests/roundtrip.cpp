#include <sply/sply.hpp>
#include <stdexcept>

void require(bool ok) {
  if (!ok)
    throw std::runtime_error("sply test failed");
}

int main() {
  sply::metadata meta{39, 123456, 5000000000ULL, 16667};
  std::uint8_t input[32] = {0, 0, 128, 63, 0,  0,  0,  192,
                            0, 0, 0,   0,  10, 20, 30, 255};
  sply::view v;
  for (int a : {255, 0, 128}) {
    input[31] = a;
    auto wire = sply::encode(meta, input, sizeof input);
    require(sply::decode(wire.data(), wire.size(), v));
    require(v.info.segment_id == 39 && v.info.frame_id == 123456 &&
            v.info.pts_us == 5000000000ULL && v.info.duration_us == 16667);
    require(v.count == 2 && v.stride == (a == 255 ? 15u : 16u));
    std::uint8_t point[16];
    for (int i = 0; i < 2; ++i)
      require(v.read(i, point) && !std::memcmp(point, input + 16 * i, 16));
    require(!v.read(2, point));
    for (size_t n = 0; n < wire.size(); ++n)
      require(!sply::decode(wire.data(), n, v));
    wire.push_back(0);
    require(!sply::decode(wire.data(), wire.size(), v));
    wire.pop_back();
    wire[0] = 'x';
    require(!sply::decode(wire.data(), wire.size(), v));
  }
  auto empty = sply::encode(meta, nullptr, 0);
  require(sply::decode(empty.data(), empty.size(), v) && !v.count &&
          v.header_size == empty.size());
  require(sply::encode(meta, input, 15).empty());
  require(sply::encode(meta, nullptr, 16).empty());
  meta.duration_us = 0;
  require(sply::encode(meta, input, 16).empty());
  meta.duration_us = 1;
  meta.pts_us = INT64_MAX;
  require(sply::encode(meta, input, 16).empty());
}
