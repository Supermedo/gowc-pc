# third_party

This folder contains the nlohmann JSON single header (version 3.12.0), used by Discord RPC, and upscaler SDK files.
The nlohmann JSON library is MIT licensed; see [nlohmann/LICENSE.MIT](nlohmann/LICENSE.MIT).

Both upscalers are optional: the exes load their DLLs at run time, and if the DLLs aren't next to the exes the
upscaler option simply doesn't show up. CMake copies whatever DLLs it finds below into the build folder.

## AMD FSR (FidelityFX SDK)

The headers are here already (`fsr/include`, `api/include`). For the DLLs, get the
[FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK) (I used v2.4.0) and copy these into
`fsr/bin/`:

- `amd_fidelityfx_loader_dx12.dll`
- `amd_fidelityfx_upscaler_dx12.dll`

AMD's licence is in `fsr/LICENSE.md`. Ship it with the DLLs.

## NVIDIA DLSS

The release zip has DLSS ready to use (`gowc_ngx.dll` and NVIDIA's `nvngx_dlss.dll`, with NVIDIA's licence in
`licenses/`). NVIDIA's licence doesn't let me put the SDK itself in this repo, so for your own build it's a
build-it-yourself thing.

1. Get the [DLSS SDK](https://github.com/NVIDIA/DLSS) (I used 310.9.16) and copy its `include/nvsdk_ngx*.h` into
   `dlss/include/`, and `lib/Windows_x86_64/x64/nvsdk_ngx_d.lib` and `lib/Windows_x86_64/rel/nvngx_dlss.dll`
   into `dlss/lib/`.
2. NVIDIA's library only links with MSVC, so there's a tiny shim DLL for it in `tools/ngx_shim`. Run
   `tools/ngx_shim/build.bat` (needs the Visual Studio 2022 C++ build tools). It writes
   `tools/ngx_shim/bin/gowc_ngx.dll`.
3. Configure and build as usual. `gowc_ngx.dll` and `nvngx_dlss.dll` get copied next to the exes.

Read NVIDIA's licence before you hand out a build that has DLSS in it.
