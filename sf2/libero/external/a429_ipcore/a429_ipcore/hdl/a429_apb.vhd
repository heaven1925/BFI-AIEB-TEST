library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

use work.a429_pkg.all;

-- ARINC 429 TX/RX core, APB3 slave.
-- TX: one/zero line driver inputs + speed select. RX: one/zero receiver outputs.
entity a429_apb is
    generic (
        CLK_HZ : positive := 100_000_000;
        NUM_TX : positive range 1 to 4 := 2;
        NUM_RX : positive range 1 to 4 := 2;
        TX_AW  : positive range 2 to 9 := 5;   -- TX FIFO depth 2**TX_AW
        RX_AW  : positive range 2 to 9 := 6;   -- RX FIFO depth 2**RX_AW
        FILT   : positive := 16
    );
    port (
        pclk      : in  std_logic;
        presetn   : in  std_logic;

        psel      : in  std_logic;
        penable   : in  std_logic;
        pwrite    : in  std_logic;
        paddr     : in  std_logic_vector(11 downto 0);
        pwdata    : in  std_logic_vector(31 downto 0);
        prdata    : out std_logic_vector(31 downto 0);
        pready    : out std_logic;
        pslverr   : out std_logic;

        tx_one_o  : out std_logic_vector(NUM_TX - 1 downto 0);
        tx_zero_o : out std_logic_vector(NUM_TX - 1 downto 0);
        tx_hs_o   : out std_logic_vector(NUM_TX - 1 downto 0);

        rx_one_i  : in  std_logic_vector(NUM_RX - 1 downto 0);
        rx_zero_i : in  std_logic_vector(NUM_RX - 1 downto 0);

        irq_o     : out std_logic
    );
end a429_apb;

architecture rtl of a429_apb is

    constant IP_ID      : std_logic_vector(31 downto 0) := x"A4290100";

    constant BLK_GLB    : std_logic_vector(3 downto 0) := "0000";
    constant BLK_TX     : std_logic_vector(3 downto 0) := "0001";
    constant BLK_RX     : std_logic_vector(3 downto 0) := "0010";

    constant R_CTRL     : natural := 0;   -- +0x00
    constant R_STAT     : natural := 1;   -- +0x04
    constant R_DATA     : natural := 2;   -- +0x08
    constant R_GAP      : natural := 3;   -- +0x0C (TX)
    constant R_LBL0     : natural := 4;   -- +0x10..0x2C (RX)

    constant G_ID       : natural := 0;   -- 0x000
    constant G_CTRL     : natural := 1;   -- 0x004
    constant G_IRQSTAT  : natural := 2;   -- 0x008
    constant G_IRQEN    : natural := 3;   -- 0x00C
    constant G_SCRATCH  : natural := 4;   -- 0x010
    constant G_CFG      : natural := 5;   -- 0x014

    type slv32_arr is array (natural range <>) of std_logic_vector(31 downto 0);
    type lbl_arr   is array (natural range <>) of std_logic_vector(255 downto 0);
    type u8_arr    is array (natural range <>) of unsigned(7 downto 0);
    type u16_arr   is array (natural range <>) of unsigned(15 downto 0);

    signal blk      : std_logic_vector(3 downto 0);
    signal ch       : natural range 0 to 3;
    signal reg      : natural range 0 to 15;
    signal wr_acc   : std_logic;
    signal rd_setup : std_logic;

    signal loopback : std_logic;
    signal irq_en   : std_logic_vector(31 downto 0);
    signal irq_stat : std_logic_vector(31 downto 0);
    signal scratch  : std_logic_vector(31 downto 0);

    -- TX
    signal tx_en, tx_hs, tx_pgen, tx_hiz : std_logic_vector(NUM_TX - 1 downto 0);
    signal tx_clr, tx_ovf                : std_logic_vector(NUM_TX - 1 downto 0);
    signal tx_wr, tx_rd                  : std_logic_vector(NUM_TX - 1 downto 0);
    signal tx_empty, tx_full, tx_busy    : std_logic_vector(NUM_TX - 1 downto 0);
    signal tx1_int, tx0_int              : std_logic_vector(NUM_TX - 1 downto 0);
    signal tx_gap                        : u8_arr(0 to NUM_TX - 1);
    signal tx_cnt                        : u16_arr(0 to NUM_TX - 1);
    signal tx_rdata                      : slv32_arr(0 to NUM_TX - 1);

    -- RX
    signal rx_en, rx_hs, rx_pchk, rx_lflt : std_logic_vector(NUM_RX - 1 downto 0);
    signal rx_clr, rx_ovf, rx_perr, rx_ferr : std_logic_vector(NUM_RX - 1 downto 0);
    signal rx_vld, rx_fe, rx_keep, rx_push : std_logic_vector(NUM_RX - 1 downto 0);
    signal rx_pop, rx_popv                : std_logic_vector(NUM_RX - 1 downto 0);
    signal rx_empty, rx_full              : std_logic_vector(NUM_RX - 1 downto 0);
    signal rx_a, rx_b                     : std_logic_vector(NUM_RX - 1 downto 0);
    signal rx_word                        : slv32_arr(0 to NUM_RX - 1) := (others => (others => '0'));
    signal rx_rdata                       : slv32_arr(0 to NUM_RX - 1);
    signal rx_lbl                         : lbl_arr(0 to NUM_RX - 1);
    signal rx_cnt                         : u16_arr(0 to NUM_RX - 1);

begin

    pready  <= '1';
    pslverr <= '0';

    blk <= paddr(11 downto 8);
    ch  <= to_integer(unsigned(paddr(7 downto 6)));
    reg <= to_integer(unsigned(paddr(5 downto 2)));

    wr_acc   <= psel and penable and pwrite;
    rd_setup <= psel and (not penable) and (not pwrite);

    ---------------------------------------------------------------------------
    -- TX channels
    ---------------------------------------------------------------------------
    tx_gen : for i in 0 to NUM_TX - 1 generate
        signal cnt_i : unsigned(TX_AW downto 0);
    begin

        tx_wr(i) <= '1' when wr_acc = '1' and blk = BLK_TX and ch = i and
                             reg = R_DATA and tx_full(i) = '0'
                    else '0';

        fifo_i : entity work.a429_fifo
            generic map (AW => TX_AW)
            port map (
                clk     => pclk,
                rst_n   => presetn,
                clr     => tx_clr(i),
                wr_en   => tx_wr(i),
                wr_data => pwdata,
                rd_en   => tx_rd(i),
                rd_data => tx_rdata(i),
                empty   => tx_empty(i),
                full    => tx_full(i),
                count   => cnt_i
            );

        tx_cnt(i) <= resize(cnt_i, 16);

        tx_i : entity work.a429_tx
            generic map (CLK_HZ => CLK_HZ)
            port map (
                clk        => pclk,
                rst_n      => presetn,
                enable     => tx_en(i),
                hi_speed   => tx_hs(i),
                par_gen    => tx_pgen(i),
                hiz_idle   => tx_hiz(i),
                gap_bits   => tx_gap(i),
                fifo_empty => tx_empty(i),
                fifo_rd    => tx_rd(i),
                fifo_data  => tx_rdata(i),
                busy       => tx_busy(i),
                tx_one     => tx1_int(i),
                tx_zero    => tx0_int(i)
            );

        -- line held at NULL during internal loopback
        tx_one_o(i)  <= tx1_int(i) and not loopback;
        tx_zero_o(i) <= tx0_int(i) and not loopback;
        tx_hs_o(i)   <= tx_hs(i);

    end generate;

    ---------------------------------------------------------------------------
    -- RX channels
    ---------------------------------------------------------------------------
    rx_gen : for i in 0 to NUM_RX - 1 generate
        signal cnt_i : unsigned(RX_AW downto 0);
        signal lbl_i : natural range 0 to 255;
        signal par_ok : std_logic;
    begin

        lb_gen : if i < NUM_TX generate
            rx_a(i) <= (tx1_int(i) and not tx0_int(i)) when loopback = '1' else rx_one_i(i);
            rx_b(i) <= (tx0_int(i) and not tx1_int(i)) when loopback = '1' else rx_zero_i(i);
        end generate;

        nolb_gen : if i >= NUM_TX generate
            rx_a(i) <= rx_one_i(i) and not loopback;
            rx_b(i) <= rx_zero_i(i) and not loopback;
        end generate;

        rx_i : entity work.a429_rx
            generic map (CLK_HZ => CLK_HZ, FILT => FILT)
            port map (
                clk       => pclk,
                rst_n     => presetn,
                enable    => rx_en(i),
                hi_speed  => rx_hs(i),
                rx_one    => rx_a(i),
                rx_zero   => rx_b(i),
                word      => rx_word(i),
                word_vld  => rx_vld(i),
                frame_err => rx_fe(i)
            );

        lbl_i  <= to_integer(unsigned(rx_word(i)(7 downto 0)));
        par_ok <= odd_parity(rx_word(i));

        rx_keep(i) <= '1' when (rx_lflt(i) = '0' or rx_lbl(i)(lbl_i) = '1') and
                               (rx_pchk(i) = '0' or par_ok = '1')
                      else '0';

        rx_push(i) <= rx_vld(i) and rx_keep(i) and not rx_full(i);

        -- pop in APB setup phase, data is ready in access phase
        rx_pop(i) <= '1' when rd_setup = '1' and blk = BLK_RX and ch = i and
                              reg = R_DATA and rx_empty(i) = '0'
                     else '0';

        fifo_i : entity work.a429_fifo
            generic map (AW => RX_AW)
            port map (
                clk     => pclk,
                rst_n   => presetn,
                clr     => rx_clr(i),
                wr_en   => rx_push(i),
                wr_data => rx_word(i),
                rd_en   => rx_pop(i),
                rd_data => rx_rdata(i),
                empty   => rx_empty(i),
                full    => rx_full(i),
                count   => cnt_i
            );

        rx_cnt(i) <= resize(cnt_i, 16);

    end generate;

    ---------------------------------------------------------------------------
    -- IRQ
    ---------------------------------------------------------------------------
    irq_proc : process(rx_empty, rx_ovf, rx_perr, rx_ferr, tx_empty, tx_busy, tx_ovf)
    begin
        irq_stat <= (others => '0');
        for i in 0 to NUM_RX - 1 loop
            irq_stat(i)     <= not rx_empty(i);
            irq_stat(8 + i) <= rx_ovf(i) or rx_perr(i) or rx_ferr(i);
        end loop;
        for i in 0 to NUM_TX - 1 loop
            irq_stat(16 + i) <= tx_empty(i) and not tx_busy(i);
            irq_stat(24 + i) <= tx_ovf(i);
        end loop;
    end process;

    irq_o <= '0' when (irq_stat and irq_en) = x"00000000" else '1';

    ---------------------------------------------------------------------------
    -- Register write
    ---------------------------------------------------------------------------
    wr_proc : process(pclk)
    begin
        if rising_edge(pclk) then
            if presetn = '0' then
                loopback <= '0';
                irq_en   <= (others => '0');
                scratch  <= (others => '0');

                tx_en   <= (others => '0');
                tx_hs   <= (others => '0');
                tx_pgen <= (others => '0');
                tx_hiz  <= (others => '0');
                tx_clr  <= (others => '0');
                tx_ovf  <= (others => '0');
                for i in 0 to NUM_TX - 1 loop
                    tx_gap(i) <= to_unsigned(4, 8);
                end loop;

                rx_en   <= (others => '0');
                rx_hs   <= (others => '0');
                rx_pchk <= (others => '0');
                rx_lflt <= (others => '0');
                rx_clr  <= (others => '0');
                rx_ovf  <= (others => '0');
                rx_perr <= (others => '0');
                rx_ferr <= (others => '0');
                for i in 0 to NUM_RX - 1 loop
                    rx_lbl(i) <= (others => '1');
                end loop;
            else
                tx_clr <= (others => '0');
                rx_clr <= (others => '0');

                if wr_acc = '1' then

                    if blk = BLK_GLB then
                        case reg is
                            when G_CTRL    => loopback <= pwdata(0);
                            when G_IRQEN   => irq_en   <= pwdata;
                            when G_SCRATCH => scratch  <= pwdata;
                            when others    => null;
                        end case;
                    end if;

                    for i in 0 to NUM_TX - 1 loop
                        if blk = BLK_TX and ch = i then
                            case reg is
                                when R_CTRL =>
                                    tx_en(i)   <= pwdata(0);
                                    tx_hs(i)   <= pwdata(1);
                                    tx_pgen(i) <= pwdata(2);
                                    tx_clr(i)  <= pwdata(3);
                                    tx_hiz(i)  <= pwdata(4);
                                when R_STAT =>
                                    if pwdata(8) = '1' then
                                        tx_ovf(i) <= '0';
                                    end if;
                                when R_GAP =>
                                    tx_gap(i) <= unsigned(pwdata(7 downto 0));
                                when others =>
                                    null;
                            end case;
                        end if;
                    end loop;

                    for i in 0 to NUM_RX - 1 loop
                        if blk = BLK_RX and ch = i then
                            case reg is
                                when R_CTRL =>
                                    rx_en(i)   <= pwdata(0);
                                    rx_hs(i)   <= pwdata(1);
                                    rx_pchk(i) <= pwdata(2);
                                    rx_clr(i)  <= pwdata(3);
                                    rx_lflt(i) <= pwdata(4);
                                when R_STAT =>
                                    if pwdata(8) = '1' then
                                        rx_ovf(i) <= '0';
                                    end if;
                                    if pwdata(9) = '1' then
                                        rx_perr(i) <= '0';
                                    end if;
                                    if pwdata(10) = '1' then
                                        rx_ferr(i) <= '0';
                                    end if;
                                when others =>
                                    for k in 0 to 7 loop
                                        if reg = R_LBL0 + k then
                                            rx_lbl(i)(32 * k + 31 downto 32 * k) <= pwdata;
                                        end if;
                                    end loop;
                            end case;
                        end if;
                    end loop;

                end if;

                -- sticky flags, set wins over clear
                for i in 0 to NUM_TX - 1 loop
                    if wr_acc = '1' and blk = BLK_TX and ch = i and
                       reg = R_DATA and tx_full(i) = '1' then
                        tx_ovf(i) <= '1';
                    end if;
                end loop;

                for i in 0 to NUM_RX - 1 loop
                    if rx_vld(i) = '1' then
                        if rx_pchk(i) = '1' and odd_parity(rx_word(i)) = '0' then
                            rx_perr(i) <= '1';
                        elsif rx_keep(i) = '1' and rx_full(i) = '1' then
                            rx_ovf(i) <= '1';
                        end if;
                    end if;
                    if rx_fe(i) = '1' then
                        rx_ferr(i) <= '1';
                    end if;
                end loop;

            end if;
        end if;
    end process;

    -- remember whether the setup phase popped a word
    popv_proc : process(pclk)
    begin
        if rising_edge(pclk) then
            if presetn = '0' then
                rx_popv <= (others => '0');
            else
                rx_popv <= rx_pop;
            end if;
        end if;
    end process;

    ---------------------------------------------------------------------------
    -- Register read
    ---------------------------------------------------------------------------
    rd_proc : process(blk, ch, reg, loopback, irq_stat, irq_en, scratch,
                      tx_en, tx_hs, tx_pgen, tx_hiz, tx_empty, tx_full, tx_busy,
                      tx_ovf, tx_cnt, tx_gap,
                      rx_en, rx_hs, rx_pchk, rx_lflt, rx_empty, rx_full,
                      rx_ovf, rx_perr, rx_ferr, rx_cnt, rx_rdata, rx_popv, rx_lbl)
        variable d : std_logic_vector(31 downto 0);
    begin
        d := (others => '0');

        if blk = BLK_GLB then
            case reg is
                when G_ID      => d := IP_ID;
                when G_CTRL    => d(0) := loopback;
                when G_IRQSTAT => d := irq_stat;
                when G_IRQEN   => d := irq_en;
                when G_SCRATCH => d := scratch;
                when G_CFG     =>
                    d(3 downto 0)   := std_logic_vector(to_unsigned(NUM_TX, 4));
                    d(7 downto 4)   := std_logic_vector(to_unsigned(NUM_RX, 4));
                    d(11 downto 8)  := std_logic_vector(to_unsigned(TX_AW, 4));
                    d(15 downto 12) := std_logic_vector(to_unsigned(RX_AW, 4));
                when others    => null;
            end case;
        end if;

        for i in 0 to NUM_TX - 1 loop
            if blk = BLK_TX and ch = i then
                case reg is
                    when R_CTRL =>
                        d(0) := tx_en(i);
                        d(1) := tx_hs(i);
                        d(2) := tx_pgen(i);
                        d(4) := tx_hiz(i);
                    when R_STAT =>
                        d(0)            := tx_empty(i);
                        d(1)            := tx_full(i);
                        d(2)            := tx_busy(i);
                        d(8)            := tx_ovf(i);
                        d(31 downto 16) := std_logic_vector(tx_cnt(i));
                    when R_GAP =>
                        d(7 downto 0) := std_logic_vector(tx_gap(i));
                    when others =>
                        null;
                end case;
            end if;
        end loop;

        for i in 0 to NUM_RX - 1 loop
            if blk = BLK_RX and ch = i then
                case reg is
                    when R_CTRL =>
                        d(0) := rx_en(i);
                        d(1) := rx_hs(i);
                        d(2) := rx_pchk(i);
                        d(4) := rx_lflt(i);
                    when R_STAT =>
                        d(0)            := rx_empty(i);
                        d(1)            := rx_full(i);
                        d(8)            := rx_ovf(i);
                        d(9)            := rx_perr(i);
                        d(10)           := rx_ferr(i);
                        d(31 downto 16) := std_logic_vector(rx_cnt(i));
                    when R_DATA =>
                        if rx_popv(i) = '1' then
                            d := rx_rdata(i);
                        end if;
                    when others =>
                        for k in 0 to 7 loop
                            if reg = R_LBL0 + k then
                                d := rx_lbl(i)(32 * k + 31 downto 32 * k);
                            end if;
                        end loop;
                end case;
            end if;
        end loop;

        prdata <= d;
    end process;

end rtl;
