library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

use work.a429_pkg.all;

-- System test of a429_apb over APB.
-- Line model: driver -> receiver, Hi-Z (11) seen as NULL.
entity tb_a429_apb is
end tb_a429_apb;

architecture sim of tb_a429_apb is

    constant CLK_HZ : positive := 100_000_000;
    constant TCLK   : time     := 10 ns;
    constant NTX    : positive := 2;
    constant NRX    : positive := 2;

    -- register addresses
    constant A_ID      : natural := 16#000#;
    constant A_GCTRL   : natural := 16#004#;
    constant A_IRQSTAT : natural := 16#008#;
    constant A_IRQEN   : natural := 16#00C#;
    constant A_SCRATCH : natural := 16#010#;
    constant A_CFG     : natural := 16#014#;

    function tx_reg(c : natural; r : natural) return natural is
    begin
        return 16#100# + c * 16#40# + r;
    end function;

    function rx_reg(c : natural; r : natural) return natural is
    begin
        return 16#200# + c * 16#40# + r;
    end function;

    constant O_CTRL : natural := 16#00#;
    constant O_STAT : natural := 16#04#;
    constant O_DATA : natural := 16#08#;
    constant O_GAP  : natural := 16#0C#;
    constant O_LBL  : natural := 16#10#;

    -- ctrl bits
    constant C_EN   : natural := 1;
    constant C_HS   : natural := 2;
    constant C_PAR  : natural := 4;
    constant C_CLR  : natural := 8;
    constant C_X10  : natural := 16;   -- TX: hiz idle / RX: label filter

    signal clk     : std_logic := '0';
    signal rst_n   : std_logic := '0';
    signal psel    : std_logic := '0';
    signal penable : std_logic := '0';
    signal pwrite  : std_logic := '0';
    signal paddr   : std_logic_vector(11 downto 0) := (others => '0');
    signal pwdata  : std_logic_vector(31 downto 0) := (others => '0');
    signal prdata  : std_logic_vector(31 downto 0);
    signal pready  : std_logic;
    signal pslverr : std_logic;

    signal tx1, tx0, hs  : std_logic_vector(NTX - 1 downto 0);
    signal ra, rb        : std_logic_vector(NRX - 1 downto 0);
    signal irq           : std_logic;

    signal done   : boolean := false;
    signal errors : natural := 0;

    -- timing monitor results (channel 0)
    signal mon_hi_min, mon_hi_max   : time := 0 ns;
    signal mon_gap_min              : time := 1 sec;
    signal mon_reset                : std_logic := '0';
    signal mon_both                 : std_logic := '0';

    function add_par(w : std_logic_vector(31 downto 0)) return std_logic_vector is
        variable r : std_logic_vector(31 downto 0) := w;
    begin
        r(31) := not odd_parity(w(30 downto 0));
        return r;
    end function;

begin

    clk <= not clk after TCLK / 2 when not done;

    dut : entity work.a429_apb
        generic map (
            CLK_HZ => CLK_HZ,
            NUM_TX => NTX,
            NUM_RX => NRX,
            TX_AW  => 2,      -- small FIFOs to test overflow
            RX_AW  => 2
        )
        port map (
            pclk    => clk,
            presetn => rst_n,
            psel    => psel,
            penable => penable,
            pwrite  => pwrite,
            paddr   => paddr,
            pwdata  => pwdata,
            prdata  => prdata,
            pready  => pready,
            pslverr => pslverr,
            tx_one_o  => tx1,
            tx_zero_o => tx0,
            tx_hs_o   => hs,
            rx_one_i  => ra,
            rx_zero_i => rb,
            irq_o   => irq
        );

    -- driver -> bus -> receiver (small transport delay)
    line_gen : for i in 0 to NRX - 1 generate
        ra(i) <= transport (tx1(i) and not tx0(i)) after 200 ns;
        rb(i) <= transport (tx0(i) and not tx1(i)) after 200 ns;
    end generate;

    -- timing monitor on TX0: high phase width and inter-word NULL
    mon_proc : process
        variable t_rise, t_fall : time := 0 ns;
        variable first          : boolean := true;
    begin
        wait until (tx1(0) xor tx0(0)) = '1' or mon_reset = '1';
        if mon_reset = '1' then
            mon_hi_min  <= 1 sec;
            mon_hi_max  <= 0 ns;
            mon_gap_min <= 1 sec;
            first       := true;
            wait until mon_reset = '0';
        else
            t_rise := now;
            if not first and (t_rise - t_fall) > 6 us and (t_rise - t_fall) < mon_gap_min then
                -- longer than a half bit -> word gap (HS)
                mon_gap_min <= t_rise - t_fall;
            end if;
            wait until (tx1(0) xor tx0(0)) = '0';
            t_fall := now;
            first  := false;
            if (t_fall - t_rise) < mon_hi_min then
                mon_hi_min <= t_fall - t_rise;
            end if;
            if (t_fall - t_rise) > mon_hi_max then
                mon_hi_max <= t_fall - t_rise;
            end if;
        end if;
    end process;

    -- both TX inputs high must only happen in hi-z mode
    both_proc : process(clk)
    begin
        if rising_edge(clk) then
            for i in 0 to NTX - 1 loop
                if tx1(i) = '1' and tx0(i) = '1' then
                    mon_both <= '1';
                end if;
            end loop;
        end if;
    end process;

    stim : process

        variable rd : std_logic_vector(31 downto 0);

        procedure apb_write(a : natural; d : std_logic_vector(31 downto 0)) is
        begin
            wait until rising_edge(clk);
            psel    <= '1';
            pwrite  <= '1';
            paddr   <= std_logic_vector(to_unsigned(a, 12));
            pwdata  <= d;
            wait until rising_edge(clk);
            penable <= '1';
            wait until rising_edge(clk);
            psel    <= '0';
            penable <= '0';
            pwrite  <= '0';
            wait for 1 ns;   -- let registers settle before checks
        end procedure;

        procedure apb_write(a : natural; d : natural) is
        begin
            apb_write(a, std_logic_vector(to_unsigned(d, 32)));
        end procedure;

        procedure apb_read(a : natural; d : out std_logic_vector(31 downto 0)) is
        begin
            wait until rising_edge(clk);
            psel    <= '1';
            pwrite  <= '0';
            paddr   <= std_logic_vector(to_unsigned(a, 12));
            wait until rising_edge(clk);
            penable <= '1';
            wait until rising_edge(clk);
            d       := prdata;
            psel    <= '0';
            penable <= '0';
        end procedure;

        procedure check(cond : boolean; msg : string) is
        begin
            if not cond then
                report "FAIL: " & msg severity error;
                errors <= errors + 1;
                wait for 0 ns;
            else
                report "ok  : " & msg severity note;
            end if;
        end procedure;

        procedure check_eq(got, exp : std_logic_vector(31 downto 0); msg : string) is
        begin
            check(got = exp, msg & " got=" & to_hstring(got) & " exp=" & to_hstring(exp));
        end procedure;

        function stat_cnt(s : std_logic_vector(31 downto 0)) return natural is
        begin
            return to_integer(unsigned(s(31 downto 16)));
        end function;

        -- wait until RX channel has n words (or timeout)
        procedure wait_rx(c : natural; n : natural; tmo : time) is
            variable s  : std_logic_vector(31 downto 0);
            variable t0 : time := now;
        begin
            loop
                apb_read(rx_reg(c, O_STAT), s);
                exit when stat_cnt(s) >= n;
                if now - t0 > tmo then
                    report "timeout waiting rx" & integer'image(c) severity error;
                    exit;
                end if;
                wait for 20 us;
            end loop;
        end procedure;

        -- wait until TX channel is idle with empty FIFO
        procedure wait_tx_idle(c : natural; tmo : time) is
            variable s  : std_logic_vector(31 downto 0);
            variable t0 : time := now;
        begin
            loop
                apb_read(tx_reg(c, O_STAT), s);
                exit when s(0) = '1' and s(2) = '0';
                if now - t0 > tmo then
                    report "timeout waiting tx" & integer'image(c) severity error;
                    exit;
                end if;
                wait for 20 us;
            end loop;
        end procedure;

        type w_arr is array (natural range <>) of std_logic_vector(31 downto 0);
        constant W3 : w_arr(0 to 2) := (x"12345678", x"0000_00A5", x"7FFF_FF01");

    begin
        rst_n <= '0';
        wait for 200 ns;
        rst_n <= '1';
        wait for 100 ns;

        -----------------------------------------------------------------------
        report "== T1: ID / CFG / scratch / reset values";
        apb_read(A_ID, rd);
        check_eq(rd, x"A4290100", "ID");
        apb_read(A_CFG, rd);
        check_eq(rd, x"00002222", "CFG (2 TX, 2 RX, AW=2)");
        apb_write(A_SCRATCH, x"DEADBEEF");
        apb_read(A_SCRATCH, rd);
        check_eq(rd, x"DEADBEEF", "scratch");
        check(tx1 = "00" and tx0 = "00", "TX outputs NULL after reset");
        check(hs = "00", "HS select low after reset");
        apb_read(tx_reg(0, O_GAP), rd);
        check_eq(rd, x"00000004", "TX gap default 4");
        apb_read(rx_reg(0, O_STAT), rd);
        check(rd(0) = '1', "RX0 empty after reset");

        -----------------------------------------------------------------------
        report "== T2: CH0 high speed, 3 words, HW parity";
        apb_write(rx_reg(0, O_CTRL), C_EN + C_HS + C_PAR);
        wait for 20 us;   -- RX syncs after 1.5 bit of NULL
        apb_write(tx_reg(0, O_CTRL), C_HS + C_PAR);    -- not enabled yet
        check(hs(0) = '1', "HS select 0 high");
        for k in W3'range loop
            apb_write(tx_reg(0, O_DATA), W3(k));
        end loop;
        apb_read(tx_reg(0, O_STAT), rd);
        check(stat_cnt(rd) = 3, "TX0 FIFO holds 3 before enable");
        mon_reset <= '1';
        wait for 1 us;
        mon_reset <= '0';
        apb_write(tx_reg(0, O_CTRL), C_EN + C_HS + C_PAR);
        wait_rx(0, 3, 2 ms);
        for k in W3'range loop
            apb_read(rx_reg(0, O_DATA), rd);
            check_eq(rd, add_par(W3(k)), "RX0 word " & integer'image(k));
        end loop;
        apb_read(rx_reg(0, O_STAT), rd);
        check(rd(0) = '1' and rd(10 downto 8) = "000", "RX0 empty, no errors");
        wait_tx_idle(0, 1 ms);
        check(mon_hi_min >= 4990 ns and mon_hi_max <= 5010 ns,
              "HS high phase 5 us (min " & time'image(mon_hi_min) &
              " max " & time'image(mon_hi_max) & ")");
        check(mon_gap_min >= 44 us,
              "HS NULL between words >= 4.5 bit (" & time'image(mon_gap_min) & ")");

        -----------------------------------------------------------------------
        report "== T3: read empty RX FIFO returns 0";
        apb_read(rx_reg(0, O_DATA), rd);
        check_eq(rd, x"00000000", "empty read");

        -----------------------------------------------------------------------
        report "== T4: CH1 low speed";
        apb_write(rx_reg(1, O_CTRL), C_EN + C_PAR);
        wait for 150 us;  -- RX syncs after 1.5 bit of NULL
        apb_write(tx_reg(1, O_CTRL), C_EN + C_PAR);
        check(hs(1) = '0', "HS select 1 low");
        apb_write(tx_reg(1, O_DATA), x"00C0FFEE");
        wait_rx(1, 1, 5 ms);
        apb_read(rx_reg(1, O_DATA), rd);
        check_eq(rd, add_par(x"00C0FFEE"), "RX1 LS word");
        apb_read(rx_reg(1, O_STAT), rd);
        check(rd(10 downto 8) = "000", "RX1 no errors");

        -----------------------------------------------------------------------
        report "== T5: speed mismatch (TX1 HS, RX1 LS) -> frame error, no word";
        apb_write(tx_reg(1, O_CTRL), C_EN + C_HS + C_PAR);
        apb_write(tx_reg(1, O_DATA), x"11111111");
        wait_tx_idle(1, 1 ms);
        wait for 400 us;
        apb_read(rx_reg(1, O_STAT), rd);
        check(stat_cnt(rd) = 0, "RX1 stored nothing");
        check(rd(10) = '1', "RX1 frame error set");
        apb_write(rx_reg(1, O_STAT), 16#700#);
        apb_read(rx_reg(1, O_STAT), rd);
        check(rd(10 downto 8) = "000", "RX1 errors cleared (W1C)");

        -----------------------------------------------------------------------
        report "== T6: parity error (TX parity off, even parity word)";
        apb_write(tx_reg(0, O_CTRL), C_EN + C_HS);     -- pass bit 31 as is
        apb_write(tx_reg(0, O_DATA), x"00000003");     -- even parity
        apb_write(tx_reg(0, O_DATA), x"00000007");     -- odd parity
        wait_tx_idle(0, 2 ms);
        wait for 50 us;
        apb_read(rx_reg(0, O_STAT), rd);
        check(stat_cnt(rd) = 1, "only good word stored");
        check(rd(9) = '1', "parity error flag");
        apb_read(rx_reg(0, O_DATA), rd);
        check_eq(rd, x"00000007", "good word");
        apb_write(rx_reg(0, O_STAT), 16#200#);

        report "== T6b: parity check off -> bad word stored";
        apb_write(rx_reg(0, O_CTRL), C_EN + C_HS);
        apb_write(tx_reg(0, O_DATA), x"00000003");
        wait_rx(0, 1, 1 ms);
        apb_read(rx_reg(0, O_DATA), rd);
        check_eq(rd, x"00000003", "bad parity word passed to SW");
        apb_read(rx_reg(0, O_STAT), rd);
        check(rd(9) = '0', "no parity flag when check off");

        -----------------------------------------------------------------------
        report "== T7: label filter";
        apb_write(rx_reg(0, O_CTRL), C_EN + C_HS + C_PAR + C_X10);
        for k in 0 to 7 loop
            apb_write(rx_reg(0, O_LBL + 4 * k), 0);
        end loop;
        apb_write(rx_reg(0, O_LBL + 4 * 5), x"00000004");  -- label 0xA2 = 5*32+2
        apb_read(rx_reg(0, O_LBL + 4 * 5), rd);
        check_eq(rd, x"00000004", "label word readback");
        apb_write(tx_reg(0, O_CTRL), C_EN + C_HS + C_PAR);
        apb_write(tx_reg(0, O_DATA), x"000001A1");  -- label A1, dropped
        apb_write(tx_reg(0, O_DATA), x"000002A2");  -- label A2, kept
        apb_write(tx_reg(0, O_DATA), x"000003A3");  -- label A3, dropped
        wait_tx_idle(0, 2 ms);
        wait for 50 us;
        apb_read(rx_reg(0, O_STAT), rd);
        check(stat_cnt(rd) = 1, "1 word passed filter");
        apb_read(rx_reg(0, O_DATA), rd);
        check_eq(rd, add_par(x"000002A2"), "label A2 word");
        apb_write(rx_reg(0, O_CTRL), C_EN + C_HS + C_PAR);  -- filter off

        -----------------------------------------------------------------------
        report "== T8: RX FIFO overflow (depth 4)";
        for k in 0 to 3 loop
            apb_write(tx_reg(0, O_DATA), std_logic_vector(to_unsigned(16#100# + k, 32)));
        end loop;
        wait_tx_idle(0, 3 ms);
        for k in 0 to 1 loop
            apb_write(tx_reg(0, O_DATA), std_logic_vector(to_unsigned(16#200# + k, 32)));
        end loop;
        wait_tx_idle(0, 3 ms);
        wait for 50 us;
        apb_read(rx_reg(0, O_STAT), rd);
        check(rd(1) = '1' and stat_cnt(rd) = 4, "RX0 full with 4");
        check(rd(8) = '1', "RX0 overflow flag");
        for k in 0 to 3 loop
            apb_read(rx_reg(0, O_DATA), rd);
            check_eq(rd, add_par(std_logic_vector(to_unsigned(16#100# + k, 32))),
                     "oldest words kept " & integer'image(k));
        end loop;
        apb_write(rx_reg(0, O_STAT), 16#100#);

        -----------------------------------------------------------------------
        report "== T9: TX FIFO overflow + clear";
        apb_write(tx_reg(0, O_CTRL), C_HS + C_PAR);   -- disabled
        for k in 0 to 5 loop
            apb_write(tx_reg(0, O_DATA), k);
        end loop;
        apb_read(tx_reg(0, O_STAT), rd);
        check(rd(1) = '1' and stat_cnt(rd) = 4, "TX0 full with 4");
        check(rd(8) = '1', "TX0 overflow flag");
        apb_write(tx_reg(0, O_CTRL), C_HS + C_PAR + C_CLR);
        apb_read(tx_reg(0, O_STAT), rd);
        check(rd(0) = '1' and stat_cnt(rd) = 0, "TX0 FIFO cleared");
        apb_write(tx_reg(0, O_STAT), 16#100#);
        apb_read(tx_reg(0, O_STAT), rd);
        check(rd(8) = '0', "TX0 overflow cleared");

        -----------------------------------------------------------------------
        report "== T10: IRQ";
        apb_write(A_IRQEN, x"00000001");   -- RX0 not empty
        check(irq = '0', "irq low");
        apb_write(tx_reg(0, O_CTRL), C_EN + C_HS + C_PAR);
        apb_write(tx_reg(0, O_DATA), x"0000ABCD");
        wait until irq = '1' for 1 ms;
        check(irq = '1', "irq on RX0 word");
        apb_read(A_IRQSTAT, rd);
        check(rd(0) = '1', "IRQSTAT RX0 bit");
        apb_read(rx_reg(0, O_DATA), rd);
        wait until rising_edge(clk);
        check(irq = '0', "irq drops after read");
        apb_write(A_IRQEN, 0);

        -----------------------------------------------------------------------
        report "== T11: internal loopback, line stays NULL";
        apb_write(A_GCTRL, 1);
        apb_write(tx_reg(1, O_CTRL), C_EN + C_HS + C_PAR);
        apb_write(rx_reg(1, O_CTRL), C_EN + C_HS + C_PAR + C_CLR);
        apb_write(rx_reg(1, O_STAT), 16#700#);
        apb_write(tx_reg(1, O_DATA), x"5555AAAA");
        wait for 20 us;
        check(tx1(1) = '0' and tx0(1) = '0', "external line NULL in loopback");
        wait_rx(1, 1, 1 ms);
        apb_read(rx_reg(1, O_DATA), rd);
        check_eq(rd, add_par(x"5555AAAA"), "loopback word");
        apb_write(A_GCTRL, 0);

        -----------------------------------------------------------------------
        report "== T12: hi-z idle";
        wait_tx_idle(1, 1 ms);
        check(mon_both = '0', "TX never drove 11 so far");
        apb_write(tx_reg(1, O_CTRL), C_EN + C_HS + C_PAR + C_X10);
        wait for 1 us;
        check(tx1(1) = '1' and tx0(1) = '1', "TX1 idle = Hi-Z (11)");
        apb_write(tx_reg(1, O_DATA), x"0F0F0F0F");
        wait_rx(1, 1, 1 ms);
        apb_read(rx_reg(1, O_DATA), rd);
        check_eq(rd, add_par(x"0F0F0F0F"), "word sent from hi-z idle");
        apb_read(rx_reg(1, O_STAT), rd);
        check(rd(10 downto 8) = "000", "no RX errors with hi-z idle");
        apb_write(tx_reg(1, O_CTRL), C_EN + C_HS + C_PAR);

        -----------------------------------------------------------------------
        report "== T13: gap register 10 bits";
        apb_write(tx_reg(0, O_GAP), 10);
        mon_reset <= '1';
        wait for 1 us;
        mon_reset <= '0';
        apb_write(tx_reg(0, O_DATA), x"00000001");
        apb_write(tx_reg(0, O_DATA), x"00000002");
        wait_tx_idle(0, 2 ms);
        check(mon_gap_min >= 104 us and mon_gap_min < 106 us,
              "gap 10.5 bit (" & time'image(mon_gap_min) & ")");
        apb_write(tx_reg(0, O_CTRL), C_EN + C_HS + C_PAR);
        apb_write(rx_reg(0, O_CTRL), C_EN + C_HS + C_PAR + C_CLR);

        -----------------------------------------------------------------------
        wait for 10 us;
        if errors = 0 then
            report "==== tb_a429_apb: ALL TESTS PASSED ====" severity note;
        else
            report "==== tb_a429_apb: " & integer'image(errors) & " FAILURES ====" severity error;
        end if;
        done <= true;
        wait;
    end process;

end sim;
