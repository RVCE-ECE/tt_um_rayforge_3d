# Verification

Install Icarus Verilog, Verilator, a C++ compiler, GNU Make and the Python dependencies in [`test/requirements.txt`](../test/requirements.txt). Run these commands from the repository root.

```sh
python -m pip install -r test/requirements.txt
make -C test
bash test/run-rtl.sh
bash test/run-vga-matrix.sh
```

## Test inventory

| Test | Evidence |
| --- | --- |
| [`test.py`](../test/test.py) and [`tb.v`](../test/tb.v) | Startup, output enables, HSYNC width, default active RGB and healthy BIST. The same suite runs on the RTL and the Tiny Tapeout routed model. |
| [`tb_torus_pose.v`](../test/rtl/tb_torus_pose.v) | Seven full rasters with sync, blanking, the exact 32,968-pixel annulus and 14,503-pixel capsule, and qualified pose transitions |
| [`tb_user_profiles.v`](../test/rtl/tb_user_profiles.v) | All 32 disk and capsule profiles, exact silhouettes, sync and blanking, plus mixed scene transitions and diagnostic entry |
| [`tb_rayforge_3d.v`](../test/rtl/tb_rayforge_3d.v) | Full-frame torus checks, scene switching, cube and torus PPM captures, and normal display selection |
| [`tb_shadow_profiles.v`](../test/rtl/tb_shadow_profiles.v) | Eleven shadow footprints across all eight light directions, radius-group growth, reset and raster blanking |
| [`tb_scene_stability.v`](../test/rtl/tb_scene_stability.v) | Rejects an excursion between matching blanking samples and accepts a stable cube request |
| [`tb_input_matrix.v`](../test/rtl/tb_input_matrix.v) | 16,384 ordered scene-word pairs, 114,688 one-bit excursions and 66 BIST pulse-length cases. An accelerated blanking strobe drives the production input qualifier. |
| [`tb_restart_phases.v`](../test/rtl/tb_restart_phases.v) | Pin behavior through 84 phased reset and enable releases |
| [`tb_renderer_visibility_bist.v`](../test/rtl/tb_renderer_visibility_bist.v) | 1,060-clock healthy PASS and injected active-black, blanking-leak and single-pixel faults |
| [`tb_pipe_active_faults.v`](../test/rtl/tb_pipe_active_faults.v) | Independently observes stuck-low renderer validity during active display and stuck-high validity in blanking |
| [`tb_lfsr_faults.v`](../test/rtl/tb_lfsr_faults.v) | Healthy signature and 32 isolated stuck-at faults in its 16 state bits |
| [`vga_matrix.cpp`](../test/vga_matrix.cpp) | All 256 input bytes at startup, then every phase, dwell and wrap of the light orbit for 12 object and view combinations |

The standalone runner puts logs and the two PPM captures in `test/sim_build/standalone/`. The [RTL workflow](../.github/workflows/test.yaml) publishes the matrix and standalone logs, Cocotb results and waveform.

## Full-raster matrix

The [reference model](../test/vga_reference.h) computes geometry from the current pixel coordinates using direct squared distances and independent line tests. It builds the RGB values, checkerboard, quantized shadow footprints and VGA sync separately from the RTL pipeline. The matrix compares every pin sample in each 800×525 raster, including blanking, and checks the diagnostic port and output enables.

The release RTL and its zero-delay functional routed netlist each passed 652 complete frames and 273,840,000 VGA samples. They produced 224 byte-identical raw frame captures. To run against a routed build, pass the extracted functional Verilog top and its Sky130HD cell models to the same runner.

```sh
bash test/run-vga-matrix.sh /path/to/routed.v /path/to/functional-cell-models.v
```

## Routed build and shuttle artifacts

The [GDS workflow](../.github/workflows/gds.yaml) builds the Sky130A macro using the `ttsky26e` flow. Its jobs also run Tiny Tapeout precheck, the routed Cocotb suite and the layout viewer. The [Docs workflow](../.github/workflows/docs.yaml) builds the shuttle datasheet from `info.yaml` and `docs/info.md`.

Placement and routing target seven loads per driver to allow room for antenna diodes. Extracted sign-off loads its own SDC and uses the nine-load limit. [Implementation constraints](../src/pnr.sdc) · [Sign-off constraints](../src/signoff.sdc) · [LibreLane timing closure](https://librelane.readthedocs.io/en/stable/usage/timing_closure/index.html)

For the shuttle submission, select the official RVCE repository and the revision with passing `test`, `gds`, and `docs` workflows. The `tt_submission` artifact identifies the exact source commit. Review the area, extracted timing and physical rule results in `GDS_logs` and the individual checks in `precheck_reports`. [RVCE GitHub Actions](https://github.com/RVCE-ECE/tt_um_rayforge_3d/actions) · [Tiny Tapeout submission guide](https://tinytapeout.com/guides/advanced-workshop/submit-your-design/)

| Measurement | Verified result |
| --- | --- |
| Mapped cell area | 11,483.5136 µm² against the 11,500 µm² budget |
| Extracted timing | Nine corners passed with minimum setup +27.1865 ns and hold +0.0803 ns |
| Electrical integrity | Zero slew, capacitance or fanout violations at the configured limits, including 0.75 ns maximum transition |
| Physical checks | Zero DRC, LVS and antenna violations, with 16 of 16 Tiny Tapeout prechecks passing |
| Hosted tests | Four RTL Cocotb tests, four routed Cocotb tests, 11 standalone runs, and the full RTL VGA matrix |

The reference results were audited against the artifacts from commit `b7d794c` before the RVCE import. Functional simulation covers the digital pin contract. Extracted timing covers the modeled corners. Board and fabricated chip behavior require physical measurement. [Reference GDS and precheck](https://github.com/S-SUJAN-S/tt_um_rayforge_3d/actions/runs/45013328367) · [Reference RTL tests](https://github.com/S-SUJAN-S/tt_um_rayforge_3d/actions/runs/45013328388)

## VGA captures

The [interactive demo](demo.html) shows eight fixed views, all 32 programmable disk and capsule profiles, and eight light directions on the face-on torus. The visual review also covered all manual object, view and angle combinations and all animated object and view combinations. The decoder uses the Tiny VGA pin mapping and the four digital levels 0, 85, 170 and 255. [Scene gallery](images/visual-gallery.png) · [Light-orbit captures](images/light-orbit.png)

To build visual review sheets from a fresh matrix capture, install Pillow and run the gallery tool.

```sh
python -m pip install 'Pillow>=10.1'
RAYFORGE_CAPTURE_DIR=test/sim_build/vga-pins bash test/run-vga-matrix.sh
python test/make-vga-gallery.py test/sim_build/vga-pins test/sim_build/vga-gallery
```
