# Optional vgpu agent-graphics tooling

This directory is an opt-in WebGPU/agent-graphics sandbox for wuBu3D. Its
dependencies stay local to `tools/vgpu` and are ignored by Git.

## Setup and smoke test

Node.js 20 or newer is required.

```sh
cd tools/vgpu
npm ci
npx vgpu install-software-renderer # Linux hosts without a GPU
npx vgpu doctor
npm run smoke
```

The Node WebGPU binding loads `libvulkan.so.1` at runtime. Check that the
loader is discoverable before running the smoke test:

```sh
ldconfig -p | grep libvulkan.so.1
```

If the loader is installed outside the default search path (for example the
software renderer bootstrapped by `npx vgpu install-software-renderer`), add
its directory to `LD_LIBRARY_PATH`:

```sh
LD_LIBRARY_PATH=/path/to/vulkan/loader:$LD_LIBRARY_PATH npm run smoke
```

The smoke test renders `gradient.wgsl` in Node, verifies that the first pixel's
blue channel is `128 ± 1`, and writes `tools/vgpu/.vgpu-out/smoke.png`. Missing
parent directories are created automatically, and the resolved output path is
printed on success. Pass an output path to `node render-gradient.mjs` to write
somewhere else.

## References

- Announcement: <https://x.com/vercel_dev/status/2136156187091427839>
- Blog: <https://vercel.com/blog/building-vgpu-a-webgpu-library-designed-by-and-for-agents>
- Source repository: <https://github.com/vercel-labs/vgpu>
- Hosted MCP endpoint: <https://vgpu.sh/docs/mcp> (unverified; not exercised
  by this smoke test and not required for rendering)
