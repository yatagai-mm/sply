## SPLY (Streaming PLY)

### Header differences from binary little-endian PLY 1.0 (XYZ + RGBA)
#### Removed

- Omit the optional input comments for the coordinate system and unit when these are fixed for the stream.
- Omit `property uchar alpha` and its byte per vertex when every vertex is opaque (alpha 255), including empty point sets. Otherwise keep the alpha property and values.

#### Added

Insert the following decimal fields as PLY comments before `element vertex`, in this order.

| Header field | Value |
| --- | --- |
| `comment segment_id` | Spatial segment number |
| `comment frame_id` | Playback frame number |
| `comment pts_us` | Presentation timestamp in microseconds |
| `comment duration_us` | Frame duration in microseconds |
