# Optix Blur

Depth of field, bokeh and lens reflections for DaVinci Resolve Studio and Nuke. The OpenFX plugin runs on Windows x64 with NVIDIA CUDA or CPU rendering.

[Download for Windows x64](https://github.com/Fenn3c/optix-blur/raw/refs/heads/main/docs/downloads/OptixBlur-1.3-Win64.zip) · [Installation](INSTALL.md) · [Interactive examples](https://fenn3c.github.io/optix-blur/) · [Watch the 36 presets](https://fenn3c.github.io/optix-blur/media/presets.mp4)

[![Night traffic with 2× oval bokeh and blue streaks](docs/media/looks/13.webp)](https://fenn3c.github.io/optix-blur/media/night.mp4)

## Focus Lab for DaVinci Resolve Color

Click a subject in the viewer to focus at its depth. **Focus Plane** highlights the sharp area in green. **Lock Focus** holds the sampled distance for manual focus pulls. An aligned depth map is required.

This separate preview build installs alongside Optix Blur 1.3. [Try the interactive example](https://fenn3c.github.io/optix-blur/#focus-lab) · [Download Focus Lab for Windows](https://fenn3c.github.io/optix-blur/downloads/OptixFocusLab-1.0-Win64.zip) · [Setup and source](focus-lab)

| Focus on the motorcycle · 2.40 m | Focus on the shelves · 3.98 m |
| --- | --- |
| ![Focus Plane highlighting the motorcycle](docs/media/focus-lab/bike-plane.webp) | ![Focus Plane highlighting the shelves](docs/media/focus-lab/background-plane.webp) |
| ![Sharp motorcycle with soft shelves](docs/media/focus-lab/bike-beauty.webp) | ![Sharp shelves behind the defocused motorcycle](docs/media/focus-lab/background-beauty.webp) |

## Focus pulls

Animate focus in meters using a depth map, use relative depth from an image channel, or apply a single focus offset. Depth Slicing separates foreground coverage from background detail. Background Fill estimates what lies behind an object as its edges soften. Three additional layers can carry their own depth maps.

| Motorcycle · Petzval 101 mm | Flowers · Double-Gauss 50 mm | Computer lab · Petzval 101 mm |
| --- | --- | --- |
| [![Red motorcycle in focus](docs/media/motorcycle.webp)](https://fenn3c.github.io/optix-blur/media/motorcycle.mp4) | [![Blue flower in focus](docs/media/flowers.webp)](https://fenn3c.github.io/optix-blur/media/flowers.mp4) | [![Foreground monitor in focus](docs/media/vintage.webp)](https://fenn3c.github.io/optix-blur/media/vintage.mp4) |
| [Watch 2.32 → 3.83 m](https://fenn3c.github.io/optix-blur/media/motorcycle.mp4) | [Watch 0.86 → 2.035 m](https://fenn3c.github.io/optix-blur/media/flowers.mp4) | [Watch 1.41 → 2.58 m](https://fenn3c.github.io/optix-blur/media/vintage.mp4) |

## Lens and aperture

[Trace light through all six lenses](https://fenn3c.github.io/optix-blur/#rays). Change the field angle, iris opening and sensor position to see which rays pass through the lens and how far apart they land on the sensor.

Choose a 10 mm fisheye, a 22 mm wide lens, two 50 mm designs, a 101 mm Petzval or a 250 mm telephoto. Adjust sensor format, aperture, field coverage, focus breathing and vignetting. Shape highlights with iris blades, a custom aperture map or a mask. Control chromatic aberration, astigmatism, coma, field curvature and swirl independently.

## Anamorphic controls

Set squeeze between 0.3× and 3× on footage that is already desqueezed. Rotate the optical axis, change compression near the edges and control breathing along one axis. Streak length, brightness, threshold and tint are independent of internal reflections.

| City Portrait | Classic 2× | Midnight Blue |
| --- | --- | --- |
| ![Round highlights](docs/media/lights/02.webp) | ![Vertical highlights](docs/media/lights/10.webp) | ![Horizontal blue streaks](docs/media/lights/13.webp) |
| Soap Bubble | Mirror Lens | Five Point |
| ![Bright rims](docs/media/lights/20.webp) | ![Annular highlights](docs/media/lights/31.webp) | ![Star aperture](docs/media/lights/32.webp) |

## Presets

Select **Presets → Look** to switch between Prime, Scope, Neon, Vintage, Prism and Iris. Use **Size Trim** and **Light Trim** for quick adjustments. **Copy Look to Controls** transfers the active preset to editable parameters. The focus animation, depth map, sensor format, quality and mix remain unchanged.

Individual nodes are available for [Nuke](presets/Nuke) and [Fusion](presets/Fusion).

## Light and rendering

Highlight Isolation limits the boost applied to sharp textures. The reflection pass traces pairs of internal reflections from up to eight bright sources. Inspect the focus map, pupil transmission, highlights and ghosts separately.

Choose Polynomial, Sequential Atlas or Direct Reference. Quality ranges from 16 to 1,792 samples per pixel. Input Encoding supports linear, display-referred and log signals.

[Source code](src) · [Build and tests](BUILD.md) · [Download checksum](docs/downloads/OptixBlur-1.3-Win64.zip.sha256) · [MIT license](LICENSE) · [Lens data and image credits](REFERENCES.md)
