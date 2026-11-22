`timescale 1ns/1ps
`default_nettype none

module tb_input_matrix;
    reg clk = 1'b0;
    always #5 clk = ~clk;

    reg rst_n = 1'b0;
    reg blank_strobe = 1'b0;
    reg [7:0] ui = 8'd0;
    tt_um_rayforge_3d dut (
        .clk(clk), .rst_n(rst_n), .ena(1'b1), .ui_in(ui), .uio_in(8'd0),
        .uo_out(), .uio_out(), .uio_oe()
    );

    wire [6:0] active_word = {dut.active_scene[5:2], dut.active_scene[6],
                              dut.active_scene[1:0]};

    task automatic settle(input integer clocks);
        repeat (clocks) @(negedge clk);
    endtask

    task automatic set_scene(input [6:0] command);
        ui[6:0] = command;
        settle(4);
    endtask

    task automatic sample_blank(input [6:0] expected);
        blank_strobe = 1'b1;
        settle(1);
        blank_strobe = 1'b0;
        if (active_word !== expected)
            $fatal(1, "Blanking commit expected %02h, got %02h (input %02h)",
                   expected, active_word, ui[6:0]);
        settle(1);
    endtask

    integer before_code, after_code, bit_index, direction, width, elapsed, switched_at;
    reg initial_request;

    initial begin
        // Compress frame intervals for the control-state sweep. The
        // production synchronizers and qualification logic remain connected.
        // Separate pin-level raster tests exercise the real beam decoder.
        force dut.scene_sample = blank_strobe;
        for (before_code = 0; before_code < 128; before_code = before_code + 1) begin
            for (after_code = 0; after_code < 128; after_code = after_code + 1) begin
                rst_n = 1'b0;
                settle(4);
                rst_n = 1'b1;
                set_scene(before_code[6:0]);
                sample_blank(7'd0);
                sample_blank(before_code[6:0]);

                set_scene(after_code[6:0]);
                sample_blank(before_code[6:0]);
                for (bit_index = 0; bit_index < 7; bit_index = bit_index + 1) begin
                    set_scene(after_code[6:0] ^ (7'd1 << bit_index));
                    set_scene(after_code[6:0]);
                    if (dut.scene_changed !== 1'b1)
                        $fatal(1, "Excursion was lost on input bit %0d", bit_index);
                    sample_blank(before_code[6:0]);
                end
                sample_blank(after_code[6:0]);
            end
        end

        for (direction = 0; direction < 2; direction = direction + 1) begin
            initial_request = direction[0];
            for (width = 1; width <= 33; width = width + 1) begin
                ui[7] = initial_request;
                settle(40);
                if (dut.bist_request !== initial_request)
                    $fatal(1, "Could not establish the BIST input level");
                switched_at = 0;
                ui[7] = !initial_request;
                for (elapsed = 1; elapsed <= width + 5; elapsed = elapsed + 1) begin
                    settle(1);
                    if (switched_at == 0 && dut.bist_request !== initial_request)
                        switched_at = elapsed;
                    if (elapsed == width) ui[7] = initial_request;
                end
                if (switched_at != (width < 32 ? 0 : 34))
                    $fatal(1, "BIST direction %0d pulse width %0d qualified at clock %0d",
                           direction, width, switched_at);
            end
        end
        release dut.scene_sample;
        $display("PASS 16,384 ordered scene pairs, 114,688 one-bit excursions, 66 BIST pulse cases");
        $finish;
    end
endmodule

`default_nettype wire
