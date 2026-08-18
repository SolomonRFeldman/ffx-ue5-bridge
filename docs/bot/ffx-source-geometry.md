# FFX source geometry: what a PMesh's own buffers hold

Measured 2026-08-17 by staging-copying bound vertex buffers out of a live process
(`MeshGeometrySource`), on `titl00.dae.phyre` and `bsil02.dae.phyre`.

> `MeshGeometrySource` has since been deleted from the mod - the measurements below stand, but the
> probe that took them no longer exists and would need rewriting to re-run any of this.

## Vertex layout is split across D3D11 input slots

A vertex is not interleaved. FFX binds one buffer per attribute:

Slot count varies by mesh. Scene geometry (`bsil02#BXASC048_0Shape`, 531 vertices in every slot):

| slot | stride | contents |
|------|--------|----------|
| 0    | 12     | POSITION, float3, **local space** |
| 1    | 12     | NORMAL, float3, unit length |
| 2    | 16     | COLOR0, **float4** — rgb shading term plus the alpha blend weight |
| 3    | 8      | TEXCOORD, float2 |

Title-screen layers are the reduced form — `0:12 1:12 2:8`, position/normal/uv with no colour. Some
meshes carry a fifth slot (`4:8`), presumably a second UV set.

Normals are unit length and repeated three times per triangle — authored flat shading, not something
reconstructable by welding positions. Colour alpha reads `1.0` on opaque terrain; the channel exists
regardless, so the blend weight is available at load time and is not stream-only.

All buffers are `D3D11_USAGE_IMMUTABLE`, `bind=0x9` (`VERTEX_BUFFER | SHADER_RESOURCE`), and report
`StructureByteStride = 0`: the stride is only stated by the game at `IASetVertexBuffers` time, never
by the buffer itself.

Slot semantics above are inferred from the values, not from the input layout. `PStreamInputLayoutD3D11`
(descriptor RVA `0x8B3610`) would state them authoritatively.

One buffer per segment per slot: `bsil02#BXASC048_0Shape` has 11 segments and 11 distinct slot-0
buffers (384/636/1440/2460/3624/4476/4536/5712/6372/7896/4776 bytes, all divisible by 12).

## Source geometry is indexed; the stream is expanded

Source vertex counts are lower than the counts stream-output reports for the same draw — 531 source
vs `verts=552`, 398 source vs `verts=792`.

Index buffers read cleanly via `IAGetIndexBuffer` (`ID3D11DeviceContext` vtable slot **80** — use the
getter polled from the already-hooked draw callback, not a new detour on the setter). They are
`DXGI_FORMAT_R16_UINT` (format 57) and `D3D11_USAGE_IMMUTABLE` like everything else.

Vertex sharing is minimal: `bsil02#BXASC048_0Shape` has 651 indices over 531 vertices, and the leading
run is purely sequential (`0, 1, 2, 3, …`). That matches the normals being repeated three times per
triangle — the geometry is authored flat-shaded, so most triangles own their vertices. Consequence:
load-time geometry is not much smaller than the streamed form; the saving is in not re-sending it
every frame, not in deduplication.

Walking Phyre for indices (`PMeshSegmentD3D11 +0x30 m_indexData`, `PIndexDataBlockBufferD3D11`
descriptor RVA `0x8B1088`) is unnecessary while the D3D getter works.

## The normals exist, and we are currently discarding them

`SoGeometryShaderCache.cs:16` says *"no FFX shader declares a NORMAL semantic"*. That is true of the
**stream-output path only** — the vertex shader consumes the normal from slot 1 and never exports it, so the SO stream
cannot carry it. The authored normals are in the asset the whole time.

The pipeline currently generates normals from welded stream positions instead. Authored normals are
strictly better: no welding-threshold artefacts, correct hard/soft edges, correct on flat or degenerate
geometry.

### Getting real normals into the per-frame stream (unproven)

The source buffers are already created with `D3D11_BIND_SHADER_RESOURCE`, so they can be bound as SRVs
without recreating anything. A route exists but is not validated:

- the SO geometry shader has `SV_PrimitiveID`, not a vertex index, so it cannot index slot 1 directly
- it would need the index buffer as an SRV plus the draw's `startIndexLocation` / `baseVertexLocation`
  (both already available at `OnDrawIndexed`) to resolve primitive -> three source vertices
- source normals are **local space** while streamed positions are world space, so they need the draw's
  world matrix — likely obtainable from the captured cb0, but not located yet

Open questions before attempting it: does every scene draw bind a normal to slot 1, and does the same
approach survive skinned draws where the VS deforms the mesh?
