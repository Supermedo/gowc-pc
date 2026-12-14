# third_party

Upscaler SDK files. Both upscalers are optional: the exes load their DLLs at run time, and if the DLLs aren't next
to the exes the upscaler option simply doesn't show up. CMake copies whatever DLLs it finds below into the build
folder.

## AMD FSR (FidelityFX SDK)

The headers are here already (`fsr/include`, `api/include`). For the DLLs, get the
[FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK) (I used v2.4.0) and copy these into
`fsr/bin/`:

- `amd_fidelityfx_loader_dx12.dll`
- `amd_fidelityfx_upscaler_dx12.dll`

AMD's licence is in `fsr/LICENSE.md`. Ship it with the DLLs.

## NVIDIA DLSS

NVIDIA's licence doesn't let me put the SDK in this repo, so DLSS is a build-it-yourself thing.

1. Get the [DLSS SDK](https://github.com/NVIDIA/DLSS) (I used 310.9.16) and copy its `include/nvsdk_ngx*.h` into
   `dlss/include/`, and `lib/Windows_x86_64/x64/nvsdk_ngx_d.lib` and `lib/Windows_x86_64/rel/nvngx_dlss.dll`
   into `dlss/lib/`.
2. NVIDIA's library only links with MSVC, so there's a tiny shim DLL for it in `tools/ngx_shim`. Run
   `tools/ngx_shim/build.bat` (needs the Visual Studio 2022 C++ build tools). It writes
   `tools/ngx_shim/bin/gowc_ngx.dll`.
3. Configure and build as usual. `gowc_ngx.dll` and `nvngx_dlss.dll` get copied next to the exes.

Read NVIDIA's licence before you hand out a build that has DLSS in it.

## Vulkan shader compiler (`shaderc`)

The optional Vulkan 1.3 renderer (`Renderer=Vulkan` in `settings.ini`, F1 screen, or `GOWC_RENDERER=vulkan`) loads
`vulkan-1.dll` from the GPU driver and `shaderc_shared.dll` (or MSYS2's `libshaderc_shared.dll`) at run time to
compile translated RSX shaders into SPIR-V. If either DLL is missing, the game stays on Direct3D 12.

It looks for `shaderc` in this order:

1. Beside the exes (`shaderc_shared.dll` or `libshaderc_shared.dll`)
2. On `PATH` (for example MSYS2's `mingw-w64-clang-x86_64-shaderc` package)
3. `%VULKAN_SDK%\Bin\shaderc_shared.dll` (if the LunarG Vulkan SDK is installed)

To have CMake copy the DLL next to the exes automatically, place `shaderc_shared.dll` (or `libshaderc_shared.dll`)
into `third_party/shaderc/bin/`.
