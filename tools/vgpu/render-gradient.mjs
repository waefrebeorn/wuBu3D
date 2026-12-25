import assert from "node:assert/strict";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { deflateSync } from "node:zlib";
import { prepareShader } from "@vgpu/wgsl/prepare";
import { effect, init, target } from "vgpu/node";

const width = 160;
const height = 90;
const outputPath =
  process.argv[2] ??
  fileURLToPath(new URL("./.vgpu-out/smoke.png", import.meta.url));

function crc32(buffer) {
  let crc = 0xffffffff;
  for (const byte of buffer) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit += 1) {
      crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0);
    }
  }
  return (crc ^ 0xffffffff) >>> 0;
}

function pngChunk(type, data) {
  const typeBytes = Buffer.from(type, "ascii");
  const length = Buffer.alloc(4);
  length.writeUInt32BE(data.length);
  const checksum = Buffer.alloc(4);
  checksum.writeUInt32BE(crc32(Buffer.concat([typeBytes, data])));
  return Buffer.concat([length, typeBytes, data, checksum]);
}

function encodePng(rgbaPixels, imageWidth, imageHeight) {
  const stride = imageWidth * 4;
  const scanlines = Buffer.alloc((stride + 1) * imageHeight);
  for (let row = 0; row < imageHeight; row += 1) {
    const outputOffset = row * (stride + 1);
    scanlines[outputOffset] = 0;
    Buffer.from(rgbaPixels.buffer, rgbaPixels.byteOffset + row * stride, stride)
      .copy(scanlines, outputOffset + 1);
  }

  const header = Buffer.alloc(13);
  header.writeUInt32BE(imageWidth, 0);
  header.writeUInt32BE(imageHeight, 4);
  header[8] = 8;
  header[9] = 6;

  return Buffer.concat([
    Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    pngChunk("IHDR", header),
    pngChunk("IDAT", deflateSync(scanlines)),
    pngChunk("IEND", Buffer.alloc(0)),
  ]);
}

const shader = prepareShader(
  readFileSync(new URL("./gradient.wgsl", import.meta.url), "utf8"),
);

const gpu = await init();
try {
  const output = target(gpu, {
    size: [width, height],
    format: "rgba8unorm",
  });

  effect(gpu, shader).draw(output);

  const pixels = await output.color.read({
    mipLevel: 0,
    region: "all",
  });

  const blue = pixels[2];
  assert.ok(
    blue !== undefined && Math.abs(blue - 128) <= 1,
    `Expected blue to be about 128, got ${blue}`,
  );

  const outputDir = dirname(outputPath);
  mkdirSync(outputDir, { recursive: true });
  writeFileSync(outputPath, encodePng(pixels, width, height));
  console.log(`PASS: blue=${blue} (±1 of 128); wrote ${outputPath}`);
} catch (error) {
  console.error(`FAIL: ${error instanceof Error ? error.message : error}`);
  process.exitCode = 1;
} finally {
  gpu.dispose();
}
