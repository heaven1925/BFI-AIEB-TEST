library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

-- Unit test of a429_rx, receiver outputs driven directly.
entity tb_a429_rx is
end tb_a429_rx;

architecture sim of tb_a429_rx is

    constant TCLK : time := 10 ns;

    signal clk      : std_logic := '0';
    signal rst_n    : std_logic := '0';
    signal enable   : std_logic := '0';
    signal hi_speed : std_logic := '1';
    signal ra, rb   : std_logic := '0';
    signal word     : std_logic_vector(31 downto 0);
    signal word_vld : std_logic;
    signal ferr     : std_logic;

    signal done     : boolean := false;
    signal errors   : natural := 0;

    signal n_vld, n_ferr : natural := 0;
    signal last_word     : std_logic_vector(31 downto 0) := (others => '0');

begin

    clk <= not clk after TCLK / 2 when not done;

    dut : entity work.a429_rx
        generic map (CLK_HZ => 100_000_000, FILT => 16)
        port map (
            clk       => clk,
            rst_n     => rst_n,
            enable    => enable,
            hi_speed  => hi_speed,
            rx_one    => ra,
            rx_zero   => rb,
            word      => word,
            word_vld  => word_vld,
            frame_err => ferr
        );

    cnt_proc : process(clk)
    begin
        if rising_edge(clk) then
            if word_vld = '1' then
                n_vld     <= n_vld + 1;
                last_word <= word;
            end if;
            if ferr = '1' then
                n_ferr <= n_ferr + 1;
            end if;
        end if;
    end process;

    stim : process

        variable v0, f0 : natural;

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

        -- one RZ bit: high phase th, null phase tn
        procedure send_bit(b : std_logic; th, tn : time) is
        begin
            ra <= b;
            rb <= not b;
            wait for th;
            ra <= '0';
            rb <= '0';
            wait for tn;
        end procedure;

        -- send nb bits of w (bit 0 first) with bit period tb
        procedure send_word(w : std_logic_vector(31 downto 0); nb : natural; tb : time) is
        begin
            for i in 0 to nb - 1 loop
                send_bit(w(i), tb / 2, tb / 2);
            end loop;
        end procedure;

        procedure gap(t : time) is
        begin
            ra <= '0';
            rb <= '0';
            wait for t;
        end procedure;

        procedure snap is
        begin
            wait until rising_edge(clk);
            v0 := n_vld;
            f0 := n_ferr;
        end procedure;

    begin
        rst_n <= '0';
        wait for 100 ns;
        rst_n <= '1';
        enable <= '1';
        gap(50 us);

        report "== R1: good HS word";
        snap;
        send_word(x"8000_0001", 32, 10 us);
        gap(40 us);
        check(n_vld = v0 + 1 and n_ferr = f0, "1 word, no error");
        check(last_word = x"8000_0001", "word value");

        report "== R2: HS word with +/-1% rate";
        snap;
        send_word(x"A5A5_5A5A", 32, 9.9 us);
        gap(40 us);
        send_word(x"5A5A_A5A5", 32, 10.1 us);
        gap(40 us);
        check(n_vld = v0 + 2 and n_ferr = f0, "both words ok");
        check(last_word = x"5A5A_A5A5", "last word value");

        report "== R3: truncated word (20 bits) -> frame error";
        snap;
        send_word(x"FFFF_FFFF", 20, 10 us);
        gap(40 us);
        check(n_vld = v0 and n_ferr = f0 + 1, "no word, 1 error");

        report "== R4: 33 bits without gap -> frame error";
        snap;
        send_word(x"0000_0001", 32, 10 us);
        send_bit('1', 5 us, 5 us);
        gap(40 us);
        check(n_vld = v0 and n_ferr = f0 + 1, "no word, 1 error");
        gap(40 us);
        snap;
        send_word(x"1234_5678", 32, 10 us);
        gap(40 us);
        check(n_vld = v0 + 1 and last_word = x"1234_5678", "recovers on next word");

        report "== R5: glitch shorter than filter is ignored";
        snap;
        for i in 0 to 31 loop
            send_bit('1', 5 us, 2 us);
            ra <= '1';               -- 80 ns glitch in null phase
            wait for 80 ns;
            ra <= '0';
            wait for 3 us - 80 ns;
        end loop;
        gap(40 us);
        check(n_vld = v0 + 1 and n_ferr = f0, "word ok despite glitches");
        check(last_word = x"FFFF_FFFF", "word value");

        report "== R6: long pulse (> filter) in null phase -> frame error";
        snap;
        for i in 0 to 31 loop
            send_bit('0', 5 us, 2 us);
            if i = 10 then
                rb <= '1';           -- 1 us extra pulse = extra bit too early
                wait for 1 us;
                rb <= '0';
                wait for 2 us;
            else
                wait for 3 us;
            end if;
        end loop;
        gap(40 us);
        check(n_vld = v0 and n_ferr >= f0 + 1, "word dropped, error");

        report "== R7: both outputs high -> frame error";
        gap(40 us);
        snap;
        send_word(x"0000_00FF", 8, 10 us);
        ra <= '1';
        rb <= '1';
        wait for 5 us;
        gap(40 us);
        check(n_vld = v0 and n_ferr = f0 + 1, "11 level rejected");

        report "== R8: ONE -> ZERO without NULL -> frame error";
        gap(40 us);
        snap;
        send_word(x"0000_0000", 4, 10 us);
        ra <= '1';
        rb <= '0';
        wait for 5 us;
        ra <= '0';
        rb <= '1';
        wait for 5 us;
        gap(40 us);
        check(n_ferr = f0 + 1 and n_vld = v0, "data->data rejected");

        report "== R9: enable mid-word, no false error, next word ok";
        enable <= '0';
        gap(40 us);
        snap;
        send_word(x"CAFE_BABE", 12, 10 us);
        enable <= '1';
        send_word(x"0000_0000", 20, 10 us);
        gap(40 us);
        check(n_ferr = f0 and n_vld = v0, "partial word ignored silently");
        send_word(x"CAFE_BABE", 32, 10 us);
        gap(40 us);
        check(n_vld = v0 + 1 and last_word = x"CAFE_BABE", "next word ok");

        report "== R10: low speed words (12.5k and 14.5k)";
        hi_speed <= '0';
        enable   <= '0';
        wait for 1 us;
        enable   <= '1';
        gap(200 us);
        snap;
        send_word(x"DEAD_BEEF", 32, 80 us);
        gap(320 us);
        send_word(x"0BAD_F00D", 32, 69 us);
        gap(320 us);
        check(n_vld = v0 + 2 and n_ferr = f0, "2 LS words");
        check(last_word = x"0BAD_F00D", "LS word value");

        report "== R11: HS traffic on LS receiver -> no word";
        snap;
        send_word(x"1111_1111", 32, 10 us);
        gap(320 us);
        check(n_vld = v0 and n_ferr >= f0 + 1, "rejected");

        wait for 10 us;
        if errors = 0 then
            report "==== tb_a429_rx: ALL TESTS PASSED ====" severity note;
        else
            report "==== tb_a429_rx: " & integer'image(errors) & " FAILURES ====" severity error;
        end if;
        done <= true;
        wait;
    end process;

end sim;
