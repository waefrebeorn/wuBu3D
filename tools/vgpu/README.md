# Optional vgpu agent-graphics tooling

This directory is an opt-in WebGPU/agent-graphics sandbox for wuBu3D. Its
dependencies stay local to `tools/vgpu` and are ignored by Git.

## Setup and smoke test

```sh
cd tools/vgpu
npm install
npx vgpu install-software-renderer # Linux hosts without a GPU
npx vgpu doctor
npm run smoke
```

The smoke test renders `gradient.wgsl` in Node, verifies that the first pixel's
blue channel is `128 ± 1`, and writes `/opt/data/cache/scratch/vgpu_smoke.png`.
Pass an output path to `node render-gradient.mjs` to write somewhere else.

## References

- Announcement: <https://x.com/vercel_dev/status/2136156187091427839>
- Blog: <https://vercel.com/blog/building-vgpu-a-webgpu-library-designed-by-and-for-agents>
- Source repository: <https://github.com/vercel-labs/vgpu>
- MCP documentation: <https://vgpu.sh/docs/mcp>
