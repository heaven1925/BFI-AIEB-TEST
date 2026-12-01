library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

-- ARINC 429 receiver.
-- one/zero: 10 = ONE, 01 = ZERO, 00 = NULL.
-- First bit on the line lands in word bit 0.
entity a429_rx is
    generic (
        CLK_HZ : positive := 100_000_000;
        FILT   : positive := 16           -- glitch filter, clocks
    );
    port (
        clk       : in  std_logic;
        rst_n     : in  std_logic;

        enable    : in  std_logic;
        hi_speed  : in  std_logic;        -- 1: 100 kbps, 0: 12.5 kbps

        rx_one    : in  std_logic;
        rx_zero   : in  std_logic;

        word      : out std_logic_vector(31 downto 0) := (others => '0');
        word_vld  : out std_logic;        -- 1 clk pulse
        frame_err : out std_logic         -- 1 clk pulse
    );
end a429_rx;

architecture rtl of a429_rx is

    constant BIT_HS : positive := CLK_HZ / 100_000;
    constant BIT_LS : positive := CLK_HZ / 12_500;
    constant CMAX   : positive := 2 * BIT_LS;

    signal a_m, a_s, b_m, b_s : std_logic := '0';

    signal cand  : std_logic_vector(1 downto 0) := "00";
    signal lvl   : std_logic_vector(1 downto 0) := "00";
    signal lvl_d : std_logic_vector(1 downto 0) := "00";
    signal fcnt  : natural range 0 to FILT - 1 := 0;

    signal cnt    : natural range 0 to CMAX := 0;  -- clocks since last bit start
    signal nbit   : natural range 0 to 32 := 0;
    signal synced : std_logic := '0';
    signal sreg   : std_logic_vector(31 downto 0) := (others => '0');
    signal word_r : std_logic_vector(31 downto 0) := (others => '0');

    signal bit_min : natural range 0 to CMAX;
    signal gap_thr : natural range 0 to CMAX;

begin

    word <= word_r;

    -- bit start spacing must be >= 3/4 bit; >= 3/2 bit of NULL closes the word
    bit_min <= (3 * BIT_HS) / 4 when hi_speed = '1' else (3 * BIT_LS) / 4;
    gap_thr <= (3 * BIT_HS) / 2 when hi_speed = '1' else (3 * BIT_LS) / 2;

    sync_proc : process(clk)
    begin
        if rising_edge(clk) then
            a_m <= rx_one;
            a_s <= a_m;
            b_m <= rx_zero;
            b_s <= b_m;
        end if;
    end process;

    filt_proc : process(clk)
    begin
        if rising_edge(clk) then
            if rst_n = '0' then
                cand  <= "00";
                lvl   <= "00";
                lvl_d <= "00";
                fcnt  <= 0;
            else
                lvl_d <= lvl;
                if (a_s & b_s) /= cand then
                    cand <= a_s & b_s;
                    fcnt <= 0;
                elsif fcnt = FILT - 1 then
                    lvl <= cand;
                else
                    fcnt <= fcnt + 1;
                end if;
            end if;
        end if;
    end process;

    dec_proc : process(clk)
    begin
        if rising_edge(clk) then
            if rst_n = '0' or enable = '0' then
                cnt       <= 0;
                nbit      <= 0;
                synced    <= '0';
                word_vld  <= '0';
                frame_err <= '0';
            else
                word_vld  <= '0';
                frame_err <= '0';

                if cnt < CMAX then
                    cnt <= cnt + 1;
                end if;

                if lvl /= lvl_d and lvl /= "00" then
                    -- new bit (or bad level)
                    cnt <= 0;
                    if synced = '1' then
                        if lvl = "11" or lvl_d /= "00" or nbit = 32 or
                           (nbit /= 0 and cnt < bit_min) then
                            frame_err <= '1';
                            nbit      <= 0;
                            synced    <= '0';
                        else
                            sreg <= lvl(1) & sreg(31 downto 1);
                            nbit <= nbit + 1;
                        end if;
                    end if;

                elsif lvl = "00" and cnt >= gap_thr then
                    -- word gap
                    synced <= '1';
                    if nbit = 32 then
                        word_r   <= sreg;
                        word_vld <= '1';
                    elsif nbit /= 0 then
                        frame_err <= '1';
                    end if;
                    nbit <= 0;
                end if;
            end if;
        end if;
    end process;

end rtl;
