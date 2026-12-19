# Install Optix Blur 1.3 on Windows x64

1. Close DaVinci Resolve and Nuke. Extract the entire Windows ZIP.
2. Copy the **OptixBlur.ofx.bundle** folder into `C:\Program Files\Common Files\OFX\Plugins`. Create the Plugins folder if needed. Windows may require administrator access. Keep the folder structure intact. When updating, back up the previous bundle outside the Plugins folder.
3. Start your host. Both applications scan the same system folder.

The installed file should be at `C:\Program Files\Common Files\OFX\Plugins\OptixBlur.ofx.bundle\Contents\Win64\OptixBlur.ofx`.

## DaVinci Resolve Studio

1. Open a clip on the Fusion page. Press **Shift + Space**, search for **Optix Blur** and click **Add**.
2. Connect MediaIn1 to **Source** and the effect output to MediaOut1.
3. To use depth, connect an aligned depth map to **Depth**, set **Depth Source** to **Depth Input** and choose the map channel. For Z values in meters, set **Depth Units** to **Meters** and animate **Focus Distance**. For relative maps, animate **Focus**.
4. Choose **Presets → Look**. The optional .setting files in presets/Fusion are editable nodes that you can drag into the flow.

## Nuke

1. Press **Tab** in the Node Graph and select **Optix Blur**. Connect the image to the first input, **Source**, and the result to a Viewer.
2. For depth, feed the second input with an aligned depth image. If the Z pass is in depth.Z, use Shuffle to copy it to red. Set **Depth Source** to **Depth Input** and **Map Channel** to **Red**.
3. For metric Z, set **Depth Units** to **Meters** and animate **Focus Distance**. For a relative map, animate **Focus**. The optional .nk files in presets/Nuke are editable nodes.

## First check

Without a depth map, use **Flat** depth and **Relative** units. Select **10 Classic 2x** and change **Focus** from 0 to 2 on an image with small lights. Set **Input Encoding** to match the image. Keep depth data free of color transformations.

If the effect is missing, verify the full path above. Avoid nested duplicate bundle folders. In Resolve Studio, check the Video Plugins preferences and restart the host after enabling the effect.

To uninstall, close both hosts and remove only the OptixBlur.ofx.bundle folder from the system OFX directory.
