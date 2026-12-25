@fragment
fn main(@location(0) uv: vec2f) -> @location(0) vec4f {
  return vec4f(
    uv.x, // red
    uv.y, // green
    0.5,  // blue
    1.0,  // alpha: fully opaque
  );
}
