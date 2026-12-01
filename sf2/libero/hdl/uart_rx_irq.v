// CoreUARTapb RX interrupt generator.
//
//   irq = RXRDY (level)  |  error pulse (PULSE_CYCLES clocks)
//
// Reason: in FIFO mode (RX_FIFO = 1) CoreUARTapb 5.2.2 clears FRAMING_ERR and PARITY_ERR NOT when
// RX data is read but only when the last data bit of the next character is received (Rx_async.v:
// clear_framing_error_en). If these flags were OR-ed into the interrupt as levels, the interrupt
// would stay at 1 until a new character arrives and the CPU could not leave the handler
// (interrupt storm).
// This module produces a short pulse only on the RISING EDGE of the error flags (FRAMING_ERR,
// PARITY_ERR, OVERFLOW). The NVIC latches the pulse as "pending"; the handler runs once, reads
// the error from the status register and the line is released.
module uart_rx_irq #(
    parameter PULSE_CYCLES = 16
) (
    input  wire CLK,
    input  wire RESETN,
    input  wire RXRDY,
    input  wire FRAMING_ERR,
    input  wire PARITY_ERR,
    input  wire OVERFLOW,
    output wire IRQ
);
    wire       err = FRAMING_ERR | PARITY_ERR | OVERFLOW;
    reg        err_d;
    reg  [4:0] cnt;

    always @(posedge CLK or negedge RESETN) begin
        if (!RESETN) begin
            err_d <= 1'b0;
            cnt   <= 5'd0;
        end else begin
            err_d <= err;
            if (err && !err_d)
                cnt <= PULSE_CYCLES[4:0];
            else if (cnt != 5'd0)
                cnt <= cnt - 5'd1;
        end
    end

    assign IRQ = RXRDY | (cnt != 5'd0);
endmodule
