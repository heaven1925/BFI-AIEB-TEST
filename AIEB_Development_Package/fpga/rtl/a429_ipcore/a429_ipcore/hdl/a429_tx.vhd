library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

use work.a429_pkg.all;

-- ARINC 429 transmitter.
-- one/zero: 10 = ONE, 01 = ZERO, 00 = NULL, 11 = Hi-Z.
-- Word bit 0 goes out first (A429 bit 1).
entity a429_tx is
    generic (
        CLK_HZ : positive := 100_000_000
    );
    port (
        clk        : in  std_logic;
        rst_n      : in  std_logic;

        enable     : in  std_logic;
        hi_speed   : in  std_logic;  -- 1: 100 kbps, 0: 12.5 kbps
        par_gen    : in  std_logic;  -- 1: bit 31 = odd parity
        hiz_idle   : in  std_logic;  -- 1: outputs 11 when idle
        gap_bits   : in  unsigned(7 downto 0);  -- min 4

        fifo_empty : in  std_logic;
        fifo_rd    : out std_logic;
        fifo_data  : in  std_logic_vector(31 downto 0);

        busy       : out std_logic;

        tx_one     : out std_logic;
        tx_zero    : out std_logic
    );
end a429_tx;

architecture rtl of a429_tx is

    constant HALF_HS : positive := CLK_HZ / 200_000;  -- 5 us
    constant HALF_LS : positive := CLK_HZ / 25_000;   -- 40 us

    type st_t is (S_IDLE, S_FETCH, S_LOAD, S_HIGH, S_NULL, S_GAP);
    signal st : st_t := S_IDLE;

    signal half  : natural range 1 to HALF_LS := HALF_LS;
    signal tmr   : natural range 0 to HALF_LS := 0;
    signal nbit  : natural range 0 to 31 := 0;
    signal ghalf : natural range 0 to 511 := 0;
    signal gmax  : natural range 0 to 511 := 8;
    signal sreg  : std_logic_vector(31 downto 0) := (others => '0');

    signal t1, t0 : std_logic := '0';

begin

    tx_one  <= t1;
    tx_zero <= t0;
    busy  <= '0' when st = S_IDLE else '1';

    tx_proc : process(clk)
        variable w : std_logic_vector(31 downto 0);
    begin
        if rising_edge(clk) then
            if rst_n = '0' then
                st      <= S_IDLE;
                fifo_rd <= '0';
                t1      <= '0';
                t0      <= '0';
                tmr     <= 0;
                nbit    <= 0;
                ghalf   <= 0;
            else
                fifo_rd <= '0';

                case st is

                    when S_IDLE =>
                        t1 <= hiz_idle;
                        t0 <= hiz_idle;
                        if enable = '1' and fifo_empty = '0' then
                            fifo_rd <= '1';
                            if hi_speed = '1' then
                                half <= HALF_HS;
                            else
                                half <= HALF_LS;
                            end if;
                            if gap_bits < 4 then
                                gmax <= 8;
                            else
                                gmax <= 2 * to_integer(gap_bits);
                            end if;
                            st <= S_FETCH;
                        end if;

                    when S_FETCH =>
                        st <= S_LOAD;

                    when S_LOAD =>
                        w := fifo_data;
                        if par_gen = '1' then
                            w(31) := not odd_parity(fifo_data(30 downto 0));
                        end if;
                        sreg <= w;
                        nbit <= 0;
                        tmr  <= 0;
                        t1   <= w(0);
                        t0   <= not w(0);
                        st   <= S_HIGH;

                    when S_HIGH =>
                        if tmr = half - 1 then
                            tmr <= 0;
                            t1  <= '0';
                            t0  <= '0';
                            st  <= S_NULL;
                        else
                            tmr <= tmr + 1;
                        end if;

                    when S_NULL =>
                        if tmr = half - 1 then
                            tmr <= 0;
                            if nbit = 31 then
                                ghalf <= 0;
                                st    <= S_GAP;
                            else
                                nbit <= nbit + 1;
                                sreg <= '0' & sreg(31 downto 1);
                                t1   <= sreg(1);
                                t0   <= not sreg(1);
                                st   <= S_HIGH;
                            end if;
                        else
                            tmr <= tmr + 1;
                        end if;

                    when S_GAP =>
                        if tmr = half - 1 then
                            tmr <= 0;
                            if ghalf = gmax - 1 then
                                st <= S_IDLE;
                            else
                                ghalf <= ghalf + 1;
                            end if;
                        else
                            tmr <= tmr + 1;
                        end if;

                end case;
            end if;
        end if;
    end process;

end rtl;
