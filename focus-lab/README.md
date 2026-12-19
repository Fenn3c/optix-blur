# Optix Blur Focus Lab

Pick a focus distance by clicking a subject in the DaVinci Resolve Color viewer. **Focus Plane** highlights the areas that fall within the selected blur radius. **Lock Focus** transfers the current reading to the manual focus control.

[Download Focus Lab 1.0 for Windows x64](https://fenn3c.github.io/optix-blur/downloads/OptixFocusLab-1.0-Win64.zip) · [SHA-256](https://fenn3c.github.io/optix-blur/downloads/OptixFocusLab-1.0-Win64.zip.sha256) · [Try the two focus positions](https://fenn3c.github.io/optix-blur/#focus-lab)

This preview build was tested on the Color page in DaVinci Resolve Studio 20.0.1 on Windows. It has its own effect ID and can run alongside Optix Blur 1.3. Keep the Focus Lab bundle installed for projects that use it.

## Install

1. Close Resolve. Extract the ZIP and copy the entire `OptixFocusLab.ofx.bundle` folder into `C:\Program Files\Common Files\OFX\Plugins`. Leave `OptixBlur.ofx.bundle` in place.
2. Restart Resolve. Open **Color → Effects → Library** and find **Optix Blur Focus Lab** under **Optix**.
3. Drag the effect onto a connection in the node graph to create a separate OFX node.

## Connect a depth map

Connect the image to the upper green input and an aligned depth map to the second green input. Choose **Depth Input**. Select **Relative** for a normalized map or **Meters** for distances in metres. The default map channel is red. For depth stored on the source image, select **Source Alpha**, **Red**, **Green** or **Blue** instead.

To use a separate depth image in Color, select the image clip in the timeline. Right-click the depth asset in the Media Pool and choose **Add as Matte for Color Page Clip**. Right-click the Focus Lab node and use **Add Matte** to select the asset. Disconnect the automatic blue key connection by dragging from the blue input into empty space. Connect the external matte's green output to the second green input on Focus Lab.

## Pick and hold focus

1. Select the Focus Lab node and enable **Pick Focus**. Choose **Open FX Overlay** from the viewer controls below the image if the reticle is hidden.
2. Click the subject. The reticle shows the sampled depth. The default 3 × 3 median rejects isolated depth noise. Use a single pixel for thin details or 5 × 5 for noisier maps.
3. Turn on **Focus Plane** to see a green highlight over the source. **Plane Radius (px)** sets the accepted geometric blur radius at a reference width of 1920 pixels. This approximation excludes aberrations and additional layers. **Turn Focus Plane off before export** to keep the overlay out of the result.
4. While Pick Focus is on, the plugin samples the same screen coordinates on each frame. It does not track a moving subject. Use **Lock Focus** to hold the current depth, then animate **Focus** or **Focus Distance (m)** manually.

An orange reticle indicates that the plugin could not obtain a valid reading. Check the depth connection, map channel, units, gain and bias. The manual range is −6 to 6 in relative mode and 0.26 to 100 m in metric mode. Flat mode has no spatial depth.

## Build and test

Follow the [Windows build instructions](https://github.com/Fenn3c/optix-blur/blob/main/BUILD.md#focus-lab). The focus picker uses the OpenFX overlay and draw suites. Its source is in `focus-lab/src`, with shared optical prescriptions, presets, ray tracing and flare code in the repository's `src` directory.
