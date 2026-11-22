# Architecture

RayForge-X turns a scene word and the current VGA beam coordinate into a color every clock. The system has one 25.175 MHz clock domain. A frame-qualified scene word controls the geometry, background and palette. The pipeline emits registered RGB and aligned sync directly to the Tiny VGA PMOD.

## Complete signal flow

```mermaid
flowchart TD
    CLK["25.175 MHz pixel clock"] --> TIM["VGA raster counters"]
    RST["Reset and Tiny Tapeout enable"] --> SYNC["Two-flop reset release"]
    SYNC --> TIM
    SYNC -.->|"Internal reset"| CFG
    SW["Scene switches ui[6:0]"] --> IN["Two-flop input synchronizers"]
    IN --> CFG["Stable-word qualifier and vertical-blank latch"]
    TIM -->|"Start of vertical blank"| CFG
    CFG --> DECODE["Shape, radius, palette and light direction"]

    subgraph PIXELS["Registered pixel pipeline"]
        G1["Stage 1 · Coverage and cube face tests"]
        G2["Stage 2 · Object hit and shading vector"]
        G3["Stage 3 · Palette selection and RGB composition"]
        G1 --> G2 --> G3
        BG["Checker phase, shadow and fog"]
        ALIGN["Ground alignment register"]
        BG --> ALIGN --> G3
        SKY["Registered sky band"] --> G3
    end

    TIM -->|"Pixel coordinates and active-video flag"| G1
    TIM -->|"Pixel coordinates and active-video flag"| BG
    TIM -->|"Row band"| SKY
    DECODE -->|"Shape and radius"| G1
    DECODE -->|"Shape, radius group and light"| BG
    DECODE -->|"Palette and light direction"| G3
    G3 -->|"RGB, blanked outside active video"| OUT["Tiny VGA PMOD pin mapping"]
    TIM -->|"Aligned active-low HSYNC and VSYNC"| OUT
    OUT --> DISPLAY["640 × 480 VGA display"]

    REQ["Diagnostic request ui[7]"] --> QUAL["Synchronizer and 32-clock qualifier"]
    TIM -->|"Beam position and frame tick"| REF["Independent RGB visibility reference"]
    REF --> BIST["Visibility comparison and 1,024-sample signature"]
    G3 -->|"Pre-pad RGB visibility"| BIST
    QUAL --> BIST
    BIST --> AUX["Seven-segment status and PASS on uio"]
```

## Pixel pipeline

For a pixel whose beam coordinates are present just before edge `E`, the three registers update as follows.

| Rising edge | Geometry path | Background path | Output |
| --- | --- | --- | --- |
| `E` | Register coverage, normal-classification fields, cube face tests and active video | Register floor enable, checker color, shadow hit and fog band | Previous samples continue through the pipeline |
| `E+1` | Select the shape hit and quantized shading vector. Forward active video. | Delay the floor fields to match geometry. Sample the sky band near the start of each line. | Aligned inputs become available to the shader |
| `E+2` | Supply the current hit and vector to the shader | Supply the matching background fields | Register the six RGB bits. The timing generator drives HSYNC and VSYNC for the same output sample. |

The beam counter advances at all three edges. For example, when pin RGB corresponds to `(0,0)`, the internal beam has reached `(3,0)`. The active-video bit travels with geometry and blanks RGB in the shader. The timing generator offsets the sync decodes to match the three registered stages.

## RTL modules

| Source | Role |
| --- | --- |
| [`tt_um_rayforge_3d.v`](../src/tt_um_rayforge_3d.v) | Tiny Tapeout wrapper, reset and switch synchronizers, scene qualification, pipeline alignment, independent visibility reference and pin mapping |
| [`vga_timing_gen.v`](../src/vga_timing_gen.v) | Raster counters, active region, aligned sync and frame tick |
| [`sphere_tracer_pipeline.v`](../src/sphere_tracer_pipeline.v) | Two-stage torus, programmable disk and capsule, and cube scan converter |
| [`perspective_ground.v`](../src/perspective_ground.v) | Progressive checker rows, checkerboard phase and screen-space shadow |
| [`phong_shading.v`](../src/phong_shading.v) | Shift-add light dot product, object palette and background compositor |
| [`bist_diagnostic.v`](../src/bist_diagnostic.v) | Signature capture, independent timer, PASS and seven-segment status |
| [`config.json`](../src/config.json) | 39.72 ns timing constraint and one-tile placement, routing and repair settings |
| [`pnr.sdc`](../src/pnr.sdc) and [`signoff.sdc`](../src/signoff.sdc) | Implementation and extracted timing constraint entry points |

## VGA timing

| Axis | Active | Front porch | Low sync pulse | Back porch | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| Horizontal, clocks | 640 | 16 | 96 | 48 | 800 |
| Vertical, lines | 480 | 10 | 2 | 33 | 525 |

Each frame has 420,000 clocks and 307,200 visible samples. The clock yields 59.9405 frames per second and about 18.414 million visible samples per second. At the pins, HSYNC is low on clocks 656–751 of each line, and VSYNC is low on lines 490–491. Each color channel maps to two Tiny VGA PMOD pins. [Pin ordering](info.md#pin-controls)

## Torus and cube

The torus is a radius-35 tube around a circle of radius 75. The screen-space center is `(320,190)`. Projection of the tube onto the image plane expands the projected centerline by a radius-35 disk. If `x` and `y` are centered integer pixel coordinates, face-on and edge-on visibility are

```text
face-on   1600 ≤ x² + y² ≤ 12100
edge-on   max(|x| − 75, 0)² + y² ≤ 1225
```

The implementation adds 10,875 to the edge-on quantity. Both poses can then use thresholds 1,600 and 12,100. The biased capsule always clears the lower threshold. A 15-bit accumulator uses `(d+1)²−d² = 2d+1` to step horizontal and vertical terms. In the middle of the edge-on capsule, the horizontal term stays at zero. A reflected six-bit addition generates signed cap steps. The scan window and symmetric end points keep the state and scanline restart bounded.

The cube uses fixed integer comparisons for the top diamond and two sides. These intervals give one of three fixed normal vectors. The torus classifiers generate pose-aware quantized normals from screen-coordinate bands and the radius state. The depth view displays a proxy derived from the same shading vector.

The programmable mode loads a radius-dependent seed into the same accumulator. `ui[0]` selects a disk or capsule and `ui[6:3]` supplies one of 16 squared radii. The shape center and capsule segment length are fixed. [Input words and seed derivation](programmable-geometry.md)

## Lighting and ground

The light uses a fixed positive vertical component and eight signed horizontal/depth directions. Opposite directions share the same arithmetic. A six-bit signed dot product selects one of seven object colors. The lit palette uses distinct RGB codes from the sky, floor and shadow. The normal, depth and silhouette modes use alternate object colors with the same background.

The checkerboard becomes visible at row 254. A shared row decoder selects horizontal pitch, line phase and vertical parity. The complete checker rows grow from 12 to 40 scanlines toward the foreground. The shadow is a screen-space footprint on an eight-pixel grid. The face-on torus uses a hollow mask, the edge-on torus uses an elongated mask, and the cube tapers its corners. Programmable disks and capsules use four footprint sizes selected by the upper two radius bits. The light direction shifts the footprint horizontally and trims half of its far edge when the light has a depth component. The footprint shares the ground path’s timing and stays behind the object.

## Controls and diagnostic

Reset or deselection asserts the reset synchronizer asynchronously. Two flip-flops synchronize release to the pixel clock. The seven scene bits pass through separate two-stage synchronizers. At beam coordinate `(0,480)`, the qualifier samples the synchronized word. It commits that word at a subsequent blanking strobe after a full stable interval. A synchronized excursion between strobes invalidates the interval. Manual directions come from `ui[6:5]`. In orbit mode the direction advances every four frames and wraps after direction 7. The counter holds while the orbit is disabled and resets to direction 0 on reset.

The diagnostic request uses a separate two-stage synchronizer and a 32-cycle qualifier. The observer compares actual pre-pad RGB visibility with an independently decoded beam reference, adjusted for renderer latency. It compacts 1,024 mismatch bits into a 16-bit signature. A 10-bit recurrence times the capture and parks after completion. A match to `0x0CB8` asserts PASS and displays a steady `P`. Lowering the request re-arms the test. The test observes black versus nonblack in its capture window. [Pin controls](info.md) · [Verification scope](verification.md)

## From RTL to layout

```mermaid
flowchart TD
    RTL["Verilog modules and Tiny Tapeout source manifest"] --> SIM["RTL simulation and full-frame VGA checks"]
    RTL --> SYN["Sky130HD synthesis"]
    PNR["Tile, clock and routing constraints"] --> SYN
    SYN --> LAYOUT["Floorplan, placement, clock tree and routing"]
    LAYOUT --> GDS["Extracted timing and GDS layout"]
    GDS --> CHECK["Tiny Tapeout precheck and routed simulation"]
    GDS --> VIEW["Physical layout viewer"]
```

[Verification commands and GitHub workflow details](verification.md)
