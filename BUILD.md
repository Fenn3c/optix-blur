# Building Optix Blur on Windows x64

## Requirements

- Python 3.11 x64.
- MinGW-w64 with a C++17 compiler. The tested toolchain is WinLibs GCC 16.2 x64 UCRT. Put g++.exe on PATH or unpack the toolchain under `build\mingw64`.
- OpenFX headers including `ofxImageEffect.h`, `ofxGPURender.h` and `ofxMessage.h`. The build script checks the OpenFX 1.4 include directory in the Resolve developer tools. To use a different installation, set the environment variable `OFX_HEADERS` to the directory that holds those files.
- The pinned Python packages in [requirements.txt](requirements.txt) include CUDA 12.8 runtime headers and NVRTC for compiling the GPU kernels. Both are build dependencies even for a CPU-only workstation.

## Build

Run these commands in PowerShell from the repository root.

```powershell
py -3.11 -m venv build\venv
.\build\venv\Scripts\python.exe -m pip install -r requirements.txt
.\build\venv\Scripts\python.exe build.py
```

NVRTC generates PTX for compute capability 7.5. The build embeds it in the module, then compiles the CPU renderer and OpenFX entry points. The resulting bundle is `dist\OptixBlur.ofx.bundle`. GPU rendering requires a compatible NVIDIA driver. On frames provided in host memory, the plugin can fall back to CPU processing.

## Focus Lab

Use the same toolchain and the OpenFX headers bundled with Resolve Studio 20, including `ofxInteract.h` and `ofxDrawSuite.h`. Run these commands from the repository root.

```powershell
.\build\venv\Scripts\python.exe build.py --focus-lab
.\build\venv\Scripts\python.exe focus-lab\tests\focus.py
.\build\venv\Scripts\python.exe tools\package_focus_lab.py
```

The separate build uses `focus-lab/src` first and shares unchanged optical code from `src`. It keeps its PTX in `build/focus-lab`. The tests require an NVIDIA GPU and compare manual focus against sampled depth on CPU and CUDA. The packaging step writes the Windows ZIP and its checksum to `docs/downloads`. For installation, copy `dist\OptixFocusLab.ofx.bundle` as described in the [Focus Lab guide](focus-lab).

## Install

Close the hosts and copy the entire bundle to `C:\Program Files\Common Files\OFX\Plugins`. Alternatively, run `.\Install.ps1` from an elevated PowerShell prompt after building. The installer backs up the previous module under `%LOCALAPPDATA%\OptixBlur\Backup`.

- In Resolve Studio, use Shift + Space in Fusion and search for **Optix Blur**. Connect the image to Source, connect a depth map to Depth, and route the output to MediaOut.
- In Nuke, press Tab and search for **Optix Blur**. The first input receives the image and the second input receives depth. Shuffle depth.Z into red when using a separate map.

Set Depth Source to **Depth Input**. Select **Meters** for metric Z and animate **Focus Distance**. For relative depth, animate **Focus**. Treat depth as data and match **Input Encoding** to the image signal. Start at Fast for previews and increase quality for the final render.

## Tests

The numerical tests load the compiled module directly. CUDA parity checks and benchmarks require a compatible NVIDIA GPU. Reports go into the ignored build directory.

```powershell
.\build\venv\Scripts\python.exe tests\check.py
.\build\venv\Scripts\python.exe tests\slicing.py
.\build\venv\Scripts\python.exe tests\edges.py
.\build\venv\Scripts\python.exe tests\looks.py
.\build\venv\Scripts\python.exe tests\bench.py
```

## Presets

Edit [presets/catalog.py](presets/catalog.py), run it with Python and rebuild. Keep the existing preset order so saved projects retain their selections. The generator updates the C++ tables and [Looks.json](presets/Looks.json). To regenerate the standalone nodes, run `presets/fusion.py` with Python and `presets/export_nuke.py` in a fresh Nuke terminal session using the -t option. The latter needs the rebuilt plugin installed. To render the 36 point-light tests to build/Lights, run `tests/lights.py` with FFmpeg on PATH.

## Demo

The [interactive gallery](docs/index.html) is a static site. Open the file locally or serve the docs directory. The photo comparisons and videos use pre-rendered examples. The ray diagram calculates refraction in the browser from the same surface data as the plugin.

Run `python tools/prepare_site.py` after changing the optical prescriptions. Use `node tests/section.cjs` to check surface intersections, refraction, stop clipping and symmetry for each lens. After a Windows build, `python tools/prepare_site.py --package` also refreshes the downloadable ZIP and its SHA-256 checksum. The package contains the OpenFX bundle, 72 editable nodes, installation instructions and license notices.
