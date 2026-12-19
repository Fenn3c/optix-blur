# Data sources and notices

The [MIT license](LICENSE) covers the original Optix Blur software, preset definitions, site code and documentation. Third-party data and demonstration images retain their own attribution and terms. External build tools, host applications, OpenFX headers and NVIDIA SDK files are separate dependencies.

## Lens parameters

[glass.inc](src/glass.inc) stores numeric lens parameters in millimeters, with absolute vertex positions and refractive indices on either side of each interface. The first surface is at zero. Positive radii place the center of curvature in the direction of light travel. A zero radius denotes a plane.

| Model | Optical data |
| --- | --- |
| Double-Gauss | Tronnier, US 2,673,491, scaled to 50 mm. [PBRT data](https://github.com/mmp/pbrt-v4-scenes/blob/master/lenses/dgauss.50mm.dat) |
| Wide | Nakamura, 22 mm. [PBRT data](https://github.com/mmp/pbrt-v4-scenes/blob/master/lenses/wide.22mm.dat) |
| Telephoto | Sigler, 250 mm. [PBRT data](https://github.com/mmp/pbrt-v4-scenes/blob/master/lenses/telephoto.250mm.dat) |
| Fisheye | Muller, 10 mm. [PBRT data](https://github.com/mmp/pbrt-v4-scenes/blob/master/lenses/fisheye.10mm.dat) |
| Petzval | Field-flattened variant with approximate d-line indices, after M. Kidger. [COMSOL, Table 1](https://doc.comsol.com/6.4/doc/com.comsol.help.models.roptics.petzval_lens/petzval_lens.html) |
| Tessar type | Geometry scaled to 50 mm with increased clear apertures. [Henry Quach, A Study of the Tessar Lens](https://henryquach.org/tessar.html) |

## Photographs and depth data

The motorcycle, flower and vintage computer examples use the [Middlebury Stereo Datasets 2014](https://vision.middlebury.edu/stereo/data/scenes2014/). See [image and disparity map usage](https://vision.middlebury.edu/stereo/data/). The images were resized and processed with Optix Blur. Each focus pull animates the focus distance on a single photograph.

Daniel Scharstein, Heiko Hirschmüller, York Kitajima, Greg Krathwohl, Nera Nesic, Xi Wang and Porter Westling. *High-Accuracy Stereo Depth Maps Using Structured Light*. German Conference on Pattern Recognition, 2014.

The night scene uses a synthetic source image and an approximate depth map. Optix Blur rendered the defocus, streaks and point-light tests.
