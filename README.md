# RayForge-X

RayForge-X is a **single-tile VGA graphics ASIC** for Tiny Tapeout TTSKY26e. An eight-bit switch word selects two torus views, a projected cube, or one of 32 disk and capsule profiles. The chip outputs 640×480 VGA at 59.94 Hz from a 25.175 MHz clock, with one raster sample per clock and no framebuffer.

![RayForge-X VGA output showing a face-on torus, a cube, a programmable disk and a programmable capsule](docs/images/project-preview.png)

[Scene gallery](docs/images/visual-gallery.png) · [Interactive VGA demo](docs/demo.html) · [Tiny Tapeout layout workflow](https://github.com/RVCE-ECE/tt_um_rayforge_3d/actions/workflows/gds.yaml)

Use **Download raw file** on the demo’s GitHub page, then open the HTML in a browser. It contains eight fixed views, all 32 programmable profiles, and eight captures of the face-on torus light orbit. [Light-orbit captures](docs/images/light-orbit.png)

## System architecture

```mermaid
flowchart TD
    UI["Scene switches"] --> SC["Qualify and latch at vertical blank"]
    CLK["25.175 MHz clock"] --> VT["VGA beam and timing"]
    VT -->|"Blanking strobe"| SC
    SC --> GE["Coverage and shading vectors"]
    SC --> BG["Checkerboard and shadow"]
    SC --> CO["Palette and RGB compositor"]
    VT -->|"Coordinates"| GE
    VT -->|"Coordinates"| BG
    GE --> CO
    BG --> CO
    CO -->|"6-bit RGB"| VGA["Tiny VGA PMOD"]
    VT -->|"Aligned sync"| VGA
    CO -->|"RGB visibility"| BIST["On-chip visibility check"]
    BIST --> AUX["PASS and seven-segment status"]
```

The curved shapes share a **15-bit squared-distance accumulator and two fixed comparisons**. A shape- and radius-dependent seed puts each coverage test in the same interval, and finite differences advance the state using an addition per raster step. The three-stage pipeline aligns coverage and background before choosing a color. A controlled synthesis comparison measured **72.5696 µm²** less mapped area with shared thresholds. [Detailed architecture](docs/architecture.md) · [Research manuscript](docs/manuscript.md) · [Reproduce the experiment](research/README.md)

## Try an input

| Input word | Frame shown |
| --- | --- |
| `0x00` | Lit face-on torus |
| `0x01` | Face-on torus with orbiting light |
| `0x02` | Lit projected cube |
| `0x04` | Lit edge-on torus |
| `0x08` | Face-on torus normals |
| `0x3E` | Disk, radius about 33.94 px |
| `0x3F` | Capsule, end-cap radius about 33.94 px |

In programmable mode, one switch selects the shape family and four switches select one of 16 squared radii. For `0x3F`, the decoder selects a capsule with radius code 7. The geometry stage tests each pixel against the squared radius `256 + 128 × 7 = 1,152` and displays the covered pixels in yellow. Shape centers and capsule length are fixed. [Full input encoding and examples](docs/programmable-geometry.md)

## Hardware and verification

Connect a Tiny VGA PMOD, supply a 25.175 MHz clock, select the design, and release reset. Start with the scene inputs low for the lit face-on torus. Hold a new input word steady for about 34 ms for it to take effect. [Pinout and bring-up](docs/info.md)

The Sky130HD design maps to **11,483.5136 µm²** in one 161.000 × 111.520 µm tile. All 256 input bytes passed the full-raster reference model on RTL and the routed netlist. [Test commands and sign-off results](docs/verification.md) · [RVCE GitHub Actions](https://github.com/RVCE-ECE/tt_um_rayforge_3d/actions)

## Project files

| Path | Contents |
| --- | --- |
| [`src/`](src) | Synthesizable Verilog and physical design constraints |
| [`info.yaml`](info.yaml) | Tiny Tapeout manifest, clock, tile size and pin labels |
| [`docs/`](docs) | Architecture, datasheet, input encoding, research paper, verification and VGA demo |
| [`research/`](research) | Reproducible comparator equivalence proof and synthesis experiment |
| [`test/`](test) | Cocotb, directed RTL tests, VGA reference model and capture tools |
| [`.github/workflows/`](.github/workflows) | RTL test, shuttle build, precheck, routed simulation and datasheet |

## Credits & Course Affiliation

This project was executed by **Sujan S, Tejasvi R Shankar, Yogesh Mahesh Bisnal, and Prathik P Kekare** as an **Experiential Learning (EL)** project under the **VLSI Physical Design course (EC373TA)**, under the guidance of **Dr. Shylashree N** (Course Faculty & Guide).

We gratefully acknowledge CoE-ICAS and the Department of Electronics and Communication Engineering, RV College of Engineering, for supporting the tapeout. [Full acknowledgments](docs/info.md#credits)

Copyright 2026 Sujan S, Tejasvi R Shankar, Yogesh Mahesh Bisnal, Prathik P Kekare. [Apache 2.0 license](LICENSE)
