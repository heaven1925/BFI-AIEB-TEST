library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

use work.a429_pkg.all;

-- Unit test of a429_tx. A line monitor decodes the one/zero outputs
-- and measures bit, high phase and gap times.
entity tb_a429_tx is
end tb_a429_tx;

architecture sim of tb_a429_tx is

    constant TCLK : time := 10 ns;

    signal clk      : std_logic := '0';
    signal rst_n    : std_logic := '0';

    signal enable   : std_logic := '0';
    signal hi_speed : std_logic := '1';
    signal par_gen  : std_logic := '0';
    signal hiz_idle : std_logic := '0';
    signal gap_bits : unsigned(7 downto 0) := to_unsigned(4, 8);

    signal f_wr     : std_logic := '0';
    signal f_wdata  : std_logic_vector(31 downto 0) := (others => '0');
    signal f_rd     : std_logic;
    signal f_rdata  : std_logic_vector(31 downto 0);
    signal f_empty  : std_logic;
    signal f_full   : std_logic;
    signal f_count  : unsigned(4 downto 0);

    signal busy     : std_logic;
    signal tx_one   : std_logic;
    signal tx_zero  : std_logic;

    signal done     : boolean := false;
    signal errors   : natural := 0;

    -- monitor
    signal mon_bitper  : time := 10 us;
    signal mon_clr     : boolean := false;
    signal mon_cnt     : natural := 0;
    signal mon_word    : std_logic_vector(31 downto 0) := (others => '0');
    signal mon_badlen  : natural := 0;
    signal mon_hi_min  : time := 1 sec;
    signal mon_hi_max  : time := 0 ns;
    signal mon_per_min : time := 1 sec;
    signal mon_per_max : time := 0 ns;
    signal mon_gap_min : time := 1 sec;
    signal mon_both    : boolean := false;

begin

    clk <= not clk after TCLK / 2 when not done;

    fifo : entity work.a429_fifo
        generic map (AW => 4)
        port map (
            clk     => clk,
            rst_n   => rst_n,
            clr     => '0',
            wr_en   => f_wr,
            wr_data => f_wdata,
            rd_en   => f_rd,
            rd_data => f_rdata,
            empty   => f_empty,
            full    => f_full,
            count   => f_count
        );

    dut : entity work.a429_tx
        generic map (CLK_HZ => 100_000_000)
        port map (
            clk        => clk,
            rst_n      => rst_n,
            enable     => enable,
            hi_speed   => hi_speed,
            par_gen    => par_gen,
            hiz_idle   => hiz_idle,
            gap_bits   => gap_bits,
            fifo_empty => f_empty,
            fifo_rd    => f_rd,
            fifo_data  => f_rdata,
            busy       => busy,
            tx_one     => tx_one,
            tx_zero    => tx_zero
        );

    -- 11 only in hi-z mode (a 11 inside a word breaks the decoded value)
    both_proc : process(clk)
    begin
        if rising_edge(clk) then
            if tx_one = '1' and tx_zero = '1' and hiz_idle = '0' then
                mon_both <= true;
            end if;
        end if;
    end process;

    -- line decoder: bit = start of ONE/ZERO, word ends after 1.5 bit of NULL
    mon_proc : process
        variable w      : std_logic_vector(31 downto 0) := (others => '0');
        variable nbit   : natural := 0;
        variable t_rise : time := 0 ns;
        variable t_prev : time := 0 ns;
        variable t_end  : time := 0 ns;
        variable have_end : boolean := false;
        variable data   : std_logic;
    begin
        wait until rst_n = '1';
        loop
            exit when done;
            data := tx_one xor tx_zero;
            if data = '0' then
                wait until (tx_one xor tx_zero) = '1' or mon_clr or done for mon_bitper * 3 / 2;
                exit when done;
            end if;

            if mon_clr then
                mon_hi_min  <= 1 sec;
                mon_hi_max  <= 0 ns;
                mon_per_min <= 1 sec;
                mon_per_max <= 0 ns;
                mon_gap_min <= 1 sec;
                have_end    := false;
                nbit        := 0;
                wait until not mon_clr;

            elsif (tx_one xor tx_zero) = '0' then
                -- timeout: word boundary
                if nbit = 32 then
                    mon_word <= w;
                    mon_cnt  <= mon_cnt + 1;
                    have_end := true;
                elsif nbit /= 0 then
                    mon_badlen <= mon_badlen + 1;
                end if;
                nbit := 0;

            else
                t_rise := now;
                if nbit = 0 then
                    if have_end and (t_rise - t_end) < mon_gap_min then
                        mon_gap_min <= t_rise - t_end;
                    end if;
                else
                    if (t_rise - t_prev) < mon_per_min then
                        mon_per_min <= t_rise - t_prev;
                    end if;
                    if (t_rise - t_prev) > mon_per_max then
                        mon_per_max <= t_rise - t_prev;
                    end if;
                end if;
                t_prev := t_rise;
                if nbit < 32 then
                    w(nbit) := tx_one;
                end if;
                nbit := nbit + 1;

                wait until (tx_one xor tx_zero) = '0';
                t_end := now;
                if (t_end - t_rise) < mon_hi_min then
                    mon_hi_min <= t_end - t_rise;
                end if;
                if (t_end - t_rise) > mon_hi_max then
                    mon_hi_max <= t_end - t_rise;
                end if;
            end if;
        end loop;
        wait;
    end process;

    stim : process

        variable c0 : natural;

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

        procedure push(w : std_logic_vector(31 downto 0)) is
        begin
            wait until rising_edge(clk);
            f_wr    <= '1';
            f_wdata <= w;
            wait until rising_edge(clk);
            f_wr    <= '0';
        end procedure;

        procedure wait_idle(tmo : time) is
        begin
            wait for 1 us;
            if busy = '1' or f_empty = '0' then
                wait until busy = '0' and f_empty = '1' for tmo;
            end if;
            wait for mon_bitper * 2;   -- let the monitor close the word
        end procedure;

        procedure wait_busy is
        begin
            if busy = '0' then
                wait until busy = '1';
            end if;
        end procedure;

        procedure mon_reset is
        begin
            mon_clr <= true;
            wait for 1 ns;
            mon_clr <= false;
            wait for 1 ns;
        end procedure;

        function with_par(w : std_logic_vector(31 downto 0)) return std_logic_vector is
            variable r : std_logic_vector(31 downto 0) := w;
        begin
            r(31) := not odd_parity(w(30 downto 0));
            return r;
        end function;

    begin
        wait for 100 ns;
        check(tx_one = '0' and tx_zero = '0', "outputs NULL in reset");
        rst_n <= '1';
        wait for 1 us;
        check(tx_one = '0' and tx_zero = '0' and busy = '0', "NULL and idle after reset");

        report "== X1: enable=0 holds the FIFO";
        push(x"11111111");
        wait for 50 us;
        check(busy = '0' and f_empty = '0' and mon_cnt = 0, "nothing sent while disabled");

        report "== X2: HS word, bit order and timing";
        mon_reset;
        c0 := mon_cnt;
        enable <= '1';
        wait until busy = '1' for 1 us;
        check(busy = '1', "busy when sending");
        wait_idle(1 ms);
        check(mon_cnt = c0 + 1, "1 word on the line");
        check(mon_word = x"11111111", "word value (bit 0 first)");
        check(mon_hi_min = 5 us and mon_hi_max = 5 us,
              "high phase 5 us (" & time'image(mon_hi_min) & ".." & time'image(mon_hi_max) & ")");
        check(mon_per_min = 10 us and mon_per_max = 10 us,
              "bit period 10 us (" & time'image(mon_per_min) & ".." & time'image(mon_per_max) & ")");

        report "== X3: back-to-back words, default gap 4 bits";
        mon_reset;
        c0 := mon_cnt;
        push(x"00000001");
        push(x"80000000");
        push(x"AAAA5555");
        wait_idle(2 ms);
        check(mon_cnt = c0 + 3, "3 words");
        check(mon_word = x"AAAA5555", "last word value");
        check(mon_gap_min >= 44.9 us and mon_gap_min <= 45.1 us,
              "NULL between words = 4.5 bit (" & time'image(mon_gap_min) & ")");

        report "== X4: parity generation";
        par_gen <= '1';
        c0 := mon_cnt;
        push(x"00000003");          -- even -> bit31 set
        wait_idle(1 ms);
        check(mon_word = with_par(x"00000003") and mon_word(31) = '1', "bit31 set for even word");
        push(x"80000007");          -- odd already -> bit31 cleared
        wait_idle(1 ms);
        check(mon_word = x"00000007", "bit31 cleared for odd word");
        check(odd_parity(mon_word) = '1', "line word has odd parity");
        par_gen <= '0';

        report "== X5: gap register";
        gap_bits <= to_unsigned(8, 8);
        mon_reset;
        push(x"00000001");
        push(x"00000002");
        wait_idle(2 ms);
        check(mon_gap_min >= 84.9 us and mon_gap_min <= 85.1 us,
              "gap 8 -> 8.5 bit (" & time'image(mon_gap_min) & ")");
        gap_bits <= to_unsigned(2, 8);
        mon_reset;
        push(x"00000001");
        push(x"00000002");
        wait_idle(2 ms);
        check(mon_gap_min >= 44.9 us and mon_gap_min <= 45.1 us,
              "gap 2 clamped to 4 (" & time'image(mon_gap_min) & ")");
        gap_bits <= to_unsigned(4, 8);

        report "== X6: low speed";
        hi_speed   <= '0';
        mon_bitper <= 80 us;
        wait for 200 us;
        mon_reset;
        c0 := mon_cnt;
        push(x"C0FFEE01");
        push(x"0BADF00D");
        wait_idle(10 ms);
        check(mon_cnt = c0 + 2, "2 LS words");
        check(mon_word = x"0BADF00D", "LS word value");
        check(mon_hi_min = 40 us and mon_hi_max = 40 us, "LS high phase 40 us");
        check(mon_per_min = 80 us and mon_per_max = 80 us, "LS bit period 80 us");
        check(mon_gap_min >= 359 us and mon_gap_min <= 361 us,
              "LS gap 4.5 bit (" & time'image(mon_gap_min) & ")");

        report "== X7: speed change applies from next word";
        c0 := mon_cnt;
        push(x"12345678");
        wait_busy;
        wait for 100 us;
        hi_speed <= '1';            -- mid-word: must not change this word
        wait_idle(5 ms);
        check(mon_cnt = c0 + 1 and mon_word = x"12345678", "word finished at old speed");
        mon_bitper <= 10 us;
        wait for 50 us;
        mon_reset;
        push(x"87654321");
        wait_idle(1 ms);
        check(mon_word = x"87654321" and mon_per_max = 10 us, "next word at new speed");

        report "== X8: disable mid-word finishes the word";
        c0 := mon_cnt;
        push(x"FFFF0000");
        push(x"0000FFFF");
        wait_busy;
        wait for 50 us;
        enable <= '0';
        wait_idle(1 ms);
        check(mon_cnt = c0 + 1 and mon_word = x"FFFF0000", "current word completed");
        check(f_empty = '0', "second word left in FIFO");
        enable <= '1';
        wait_idle(1 ms);
        check(mon_cnt = c0 + 2 and mon_word = x"0000FFFF", "second word after re-enable");

        report "== X9: hi-z idle";
        check(not mon_both, "no 11 on the line so far");
        hiz_idle <= '1';
        wait for 1 us;
        check(tx_one = '1' and tx_zero = '1', "idle outputs 11");
        c0 := mon_cnt;
        push(x"5A5A5A5A");
        wait_busy;
        wait for 1 us;
        check(not (tx_one = '1' and tx_zero = '1'), "driven while sending");
        wait until busy = '0' for 1 ms;
        wait for 1 us;
        check(tx_one = '1' and tx_zero = '1', "back to 11 after word");
        check(mon_cnt = c0 + 1 and mon_word = x"5A5A5A5A", "word ok from hi-z idle");
        check(not mon_both, "no 11 with hi-z off");
        hiz_idle <= '0';

        report "== X10: reset mid-word -> NULL immediately";
        push(x"FFFFFFFF");
        wait_busy;
        wait for 30 us;
        rst_n <= '0';
        wait for 20 ns;
        check(tx_one = '0' and tx_zero = '0' and busy = '0', "NULL in reset");
        rst_n <= '1';

        check(mon_badlen <= 1, "no broken words except the reset one (" &
              integer'image(mon_badlen) & ")");

        wait for 10 us;
        if errors = 0 then
            report "==== tb_a429_tx: ALL TESTS PASSED ====" severity note;
        else
            report "==== tb_a429_tx: " & integer'image(errors) & " FAILURES ====" severity error;
        end if;
        done <= true;
        wait;
    end process;

end sim;
