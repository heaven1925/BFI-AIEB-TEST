library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

use work.a429_pkg.all;

-- a429_tx -> line -> a429_rx with random words, both speeds.
entity tb_a429_txrx is
    generic (
        N_HS : positive := 200;
        N_LS : positive := 20
    );
end tb_a429_txrx;

architecture sim of tb_a429_txrx is

    constant TCLK : time := 10 ns;
    constant NMAX : positive := 256;

    signal clk      : std_logic := '0';
    signal rst_n    : std_logic := '0';
    signal hi_speed : std_logic := '1';
    signal enable   : std_logic := '0';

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
    signal rx_one   : std_logic;
    signal rx_zero  : std_logic;

    signal word     : std_logic_vector(31 downto 0);
    signal word_vld : std_logic;
    signal ferr     : std_logic;

    type w_arr is array (0 to NMAX - 1) of std_logic_vector(31 downto 0);
    signal exp_q    : w_arr;
    signal exp_wr   : natural := 0;
    signal rx_n     : natural := 0;
    signal n_bad    : natural := 0;
    signal n_ferr   : natural := 0;
    signal n_perr   : natural := 0;

    signal done     : boolean := false;
    signal errors   : natural := 0;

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

    tx : entity work.a429_tx
        generic map (CLK_HZ => 100_000_000)
        port map (
            clk        => clk,
            rst_n      => rst_n,
            enable     => enable,
            hi_speed   => hi_speed,
            par_gen    => '1',
            hiz_idle   => '0',
            gap_bits   => to_unsigned(4, 8),
            fifo_empty => f_empty,
            fifo_rd    => f_rd,
            fifo_data  => f_rdata,
            busy       => busy,
            tx_one     => tx_one,
            tx_zero    => tx_zero
        );

    -- line: transport delay + receiver propagation
    rx_one  <= transport tx_one  after 350 ns;
    rx_zero <= transport tx_zero after 350 ns;

    rx : entity work.a429_rx
        generic map (CLK_HZ => 100_000_000, FILT => 16)
        port map (
            clk       => clk,
            rst_n     => rst_n,
            enable    => '1',
            hi_speed  => hi_speed,
            rx_one    => rx_one,
            rx_zero   => rx_zero,
            word      => word,
            word_vld  => word_vld,
            frame_err => ferr
        );

    -- compare every received word with the expected queue
    chk_proc : process(clk)
    begin
        if rising_edge(clk) then
            if word_vld = '1' then
                if rx_n >= exp_wr or word /= exp_q(rx_n mod NMAX) then
                    n_bad <= n_bad + 1;
                    report "mismatch #" & integer'image(rx_n) & " got " & to_hstring(word) &
                           " exp " & to_hstring(exp_q(rx_n mod NMAX)) severity error;
                end if;
                if odd_parity(word) = '0' then
                    n_perr <= n_perr + 1;
                end if;
                rx_n <= rx_n + 1;
            end if;
            if ferr = '1' then
                n_ferr <= n_ferr + 1;
            end if;
        end if;
    end process;

    stim : process

        variable lfsr : std_logic_vector(31 downto 0) := x"ACE1F00D";
        variable w    : std_logic_vector(31 downto 0);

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

        procedure next_rand is
        begin
            for i in 0 to 31 loop
                lfsr := lfsr(30 downto 0) & (lfsr(31) xor lfsr(21) xor lfsr(1) xor lfsr(0));
            end loop;
        end procedure;

        procedure send(cnt : natural) is
        begin
            for k in 1 to cnt loop
                next_rand;
                w := lfsr;
                if k = 1 then
                    w := x"00000000";     -- corner words first
                elsif k = 2 then
                    w := x"FFFFFFFF";
                end if;
                wait for 1 ns;            -- full flag settles after the last write
                if f_full = '1' then
                    wait until f_full = '0';
                end if;
                wait until rising_edge(clk);
                f_wr    <= '1';
                f_wdata <= w;
                w(31)   := not odd_parity(w(30 downto 0));
                exp_q(exp_wr mod NMAX) <= w;
                exp_wr  <= exp_wr + 1;
                wait until rising_edge(clk);
                f_wr    <= '0';
            end loop;
        end procedure;

        procedure drain(tmo : time) is
        begin
            wait for 1 us;
            if rx_n /= exp_wr then
                wait until rx_n = exp_wr for tmo;
            end if;
        end procedure;

    begin
        wait for 100 ns;
        rst_n <= '1';
        wait for 50 us;             -- receiver sync
        enable <= '1';

        report "== high speed, " & integer'image(N_HS) & " random words";
        send(N_HS);
        drain(N_HS * 400 us);
        check(rx_n = exp_wr, "HS all received (" & integer'image(rx_n) & "/" & integer'image(exp_wr) & ")");

        report "== low speed, " & integer'image(N_LS) & " random words";
        wait until busy = '0';
        hi_speed <= '0';
        wait for 500 us;            -- receiver re-sync at new speed
        send(N_LS);
        drain(N_LS * 3200 us);
        check(rx_n = exp_wr, "LS all received (" & integer'image(rx_n) & "/" & integer'image(exp_wr) & ")");

        check(n_bad = 0,  "no mismatches (" & integer'image(n_bad) & ")");
        check(n_ferr = 0, "no frame errors (" & integer'image(n_ferr) & ")");
        check(n_perr = 0, "all words odd parity (" & integer'image(n_perr) & ")");

        wait for 10 us;
        if errors = 0 then
            report "==== tb_a429_txrx: ALL TESTS PASSED ====" severity note;
        else
            report "==== tb_a429_txrx: " & integer'image(errors) & " FAILURES ====" severity error;
        end if;
        done <= true;
        wait;
    end process;

end sim;
