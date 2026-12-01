library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

-- Sync FIFO, 32-bit, depth 2**AW. rd_data valid one clock after rd_en.
entity a429_fifo is
    generic (
        AW : positive := 5
    );
    port (
        clk     : in  std_logic;
        rst_n   : in  std_logic;
        clr     : in  std_logic;

        wr_en   : in  std_logic;
        wr_data : in  std_logic_vector(31 downto 0);

        rd_en   : in  std_logic;
        rd_data : out std_logic_vector(31 downto 0);

        empty   : out std_logic;
        full    : out std_logic;
        count   : out unsigned(AW downto 0)
    );
end a429_fifo;

architecture rtl of a429_fifo is

    constant DEPTH : natural := 2 ** AW;

    type mem_t is array (0 to DEPTH - 1) of std_logic_vector(31 downto 0);
    signal mem : mem_t;

    signal wp    : unsigned(AW - 1 downto 0) := (others => '0');
    signal rp    : unsigned(AW - 1 downto 0) := (others => '0');
    signal cnt   : unsigned(AW downto 0)     := (others => '0');

    signal do_wr : std_logic;
    signal do_rd : std_logic;

begin

    do_wr <= '1' when wr_en = '1' and cnt /= DEPTH and clr = '0' else '0';
    do_rd <= '1' when rd_en = '1' and cnt /= 0     and clr = '0' else '0';

    -- no reset here so it can map to RAM
    mem_proc : process(clk)
    begin
        if rising_edge(clk) then
            if do_wr = '1' then
                mem(to_integer(wp)) <= wr_data;
            end if;
            if do_rd = '1' then
                rd_data <= mem(to_integer(rp));
            end if;
        end if;
    end process;

    ptr_proc : process(clk)
    begin
        if rising_edge(clk) then
            if rst_n = '0' or clr = '1' then
                wp  <= (others => '0');
                rp  <= (others => '0');
                cnt <= (others => '0');
            else
                if do_wr = '1' then
                    wp <= wp + 1;
                end if;
                if do_rd = '1' then
                    rp <= rp + 1;
                end if;
                if do_wr = '1' and do_rd = '0' then
                    cnt <= cnt + 1;
                elsif do_wr = '0' and do_rd = '1' then
                    cnt <= cnt - 1;
                end if;
            end if;
        end if;
    end process;

    empty <= '1' when cnt = 0     else '0';
    full  <= '1' when cnt = DEPTH else '0';
    count <= cnt;

end rtl;
