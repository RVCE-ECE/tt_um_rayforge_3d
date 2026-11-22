#include "Vtt_um_rayforge_3d.h"
#include "vga_reference.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
using Frame = std::vector<std::uint8_t>;

Frame reference_frame(const raster::Scene& scene, int angle) {
    Frame expected;
    expected.reserve(raster::frame_samples);
    for (int y = 0; y < raster::height; ++y) {
        for (int x = 0; x < raster::width; ++x) {
            expected.push_back(raster::pin_byte(scene, angle, x, y));
        }
    }
    return expected;
}

class Simulation {
public:
    void boot(unsigned command) {
        chip.ena = 1;
        chip.rst_n = 0;
        chip.uio_in = 0;
        chip.ui_in = command;
        advance(8);
        chip.rst_n = 1;
        int elapsed = 0;
        bool previous_vsync = chip.uo_out & 8;
        while (elapsed < raster::frame_samples) {
            tick();
            const bool vsync = chip.uo_out & 8;
            if (previous_vsync && !vsync) {
                // Allow the second vertical blank to commit the scene. From
                // the recovered VSYNC edge, 35 lines reach the active origin.
                advance(raster::frame_samples + 35 * raster::width);
                return;
            }
            previous_vsync = vsync;
            ++elapsed;
        }
        throw std::runtime_error("Timed out recovering the first falling VSYNC edge");
    }

    void check_frame(const Frame& expected, unsigned command, int number,
                     const std::filesystem::path& capture = {}) {
        Frame actual;
        if (!capture.empty()) actual.reserve(raster::frame_samples);

        for (int sample = 0; sample < raster::frame_samples; ++sample) {
            const bool bist = (command & 0x80) != 0;
            const bool status_ok = bist ? chip.uio_out == 0xf3 :
                                   (chip.uio_out == 0x4f || chip.uio_out == 0x5e);
            if (chip.uo_out != expected[sample] || chip.uio_oe != 0xff || !status_ok) {
                std::ostringstream error;
                error << "command 0x" << std::hex << command << std::dec << ", frame " << number
                      << ", pixel (" << sample % raster::width << ',' << sample / raster::width
                      << "), expected pins 0x" << std::hex << unsigned(expected[sample])
                      << ", actual 0x" << unsigned(chip.uo_out) << ", diagnostic 0x"
                      << unsigned(chip.uio_out) << ", enables 0x" << unsigned(chip.uio_oe);
                throw std::runtime_error(error.str());
            }
            if (!capture.empty()) actual.push_back(chip.uo_out);
            tick();
        }

        if (!capture.empty()) {
            std::ofstream stream(capture, std::ios::binary);
            if (!stream.write(reinterpret_cast<const char*>(actual.data()), actual.size())) {
                throw std::runtime_error("Could not write " + capture.string());
            }
        }
    }

private:
    Vtt_um_rayforge_3d chip;

    void tick() {
        chip.clk = 1;
        chip.eval();
        chip.clk = 0;
        chip.eval();
    }

    void advance(int clocks) {
        for (int cycle = 0; cycle < clocks; ++cycle) tick();
    }
};

std::filesystem::path frame_path(const std::filesystem::path& directory,
                                 const char* family, unsigned command, int angle) {
    if (directory.empty()) return {};
    std::ostringstream name;
    name << family << '-' << std::hex << std::setw(2) << std::setfill('0') << command
         << '-' << angle << ".bin";
    return directory / name.str();
}

void check_commands(Simulation& sim, const std::filesystem::path& capture) {
    for (unsigned word = 0; word < 128; ++word) {
        const raster::Scene scene(word);
        const int angle = scene.animate ? 0 : scene.manual_angle;
        const Frame expected = reference_frame(scene, angle);
        sim.boot(word);
        sim.check_frame(expected, word, 0, frame_path(capture, "command", word, angle));
        sim.boot(word | 0x80);
        sim.check_frame(expected, word | 0x80, 0);
    }
    std::cout << "PASS 256 cold-start input bytes, all 128 scene words with BIST off and on\n";
}

void check_animation(Simulation& sim, const std::filesystem::path& capture) {
    for (unsigned object = 0; object < 3; ++object) {
        for (unsigned view = 0; view < 4; ++view) {
            // Auto mode overrides the nonzero manual direction bits.
            const unsigned word = 0x61 | (object << 1) | (view << 3);
            const raster::Scene scene(word);
            sim.boot(word);
            for (int angle = 0; angle < 8; ++angle) {
                const Frame expected = reference_frame(scene, angle);
                for (int repeat = 0; repeat < 4; ++repeat) {
                    sim.check_frame(expected, word, angle * 4 + repeat,
                                    repeat == 0 ? frame_path(capture, "orbit", word, angle) :
                                                  std::filesystem::path{});
                }
            }
            sim.check_frame(reference_frame(scene, 0), word, 32);
        }
    }
    std::cout << "PASS all 8 phases, four-frame dwell and wrap, in 12 animated object/view pairs\n";
}
}

int main(int argc, char** argv) {
    try {
        if (argc > 2) throw std::runtime_error("Usage: vga-matrix [capture-directory]");
        const std::filesystem::path capture = argc == 2 ? argv[1] : "";
        if (!capture.empty()) std::filesystem::create_directories(capture);
        Simulation simulation;
        check_commands(simulation, capture);
        check_animation(simulation, capture);
        std::cout << "PASS 652 complete frames and 273,840,000 VGA pin samples\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
