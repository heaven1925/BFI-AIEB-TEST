-- AIEB wrapper of the ARINC 429 IP core (libero/external/a429_ipcore, entity a429_apb).
--
-- Fixes the generics for this board and exposes scalar ports for the SmartDesign:
--   2 transmitters -> HI-8596 #1 / #2 line drivers:  TXn_ONE -> TX1IN, TXn_ZERO -> TX0IN,
--                                                     TXn_SLP -> SLP (1 = high speed, 100 kbit/s)
--   2 receivers    <- HI-8591 #1 / #2 line receivers: ROUTA -> RXn_ONE, ROUTB -> RXn_ZERO
--   APB3 slave (4 KB window, FIC_0 APB slot 5) and one interrupt output (level, active high).
--
-- #1 / #2 are the devices as wired on the AIEB board; the CSV maps TX1/RX1 to the pins that
-- the pin selection document calls CH2 (verified with the Ballard on 01.12.2026).
-- Clock: FIC_0 clock (GL0) = 100 MHz; CLK_HZ must match it (bit timing is derived from it).
-- After reset every transmitter is disabled and drives NULL (TX1IN = TX0IN = 0), which is the
-- default output state required by the AIEB document (R44/R45 pull-downs fitted).
library ieee;
use ieee.std_logic_1164.all;

entity a429_ip_aieb is
    port (
        PCLK     : in  std_logic;
        PRESETN  : in  std_logic;

        PSEL     : in  std_logic;
        PENABLE  : in  std_logic;
        PWRITE   : in  std_logic;
        PADDR    : in  std_logic_vector(11 downto 0);
        PWDATA   : in  std_logic_vector(31 downto 0);
        PRDATA   : out std_logic_vector(31 downto 0);
        PREADY   : out std_logic;
        PSLVERR  : out std_logic;

        TX1_ONE  : out std_logic;
        TX1_ZERO : out std_logic;
        TX1_SLP  : out std_logic;
        TX2_ONE  : out std_logic;
        TX2_ZERO : out std_logic;
        TX2_SLP  : out std_logic;

        RX1_ONE  : in  std_logic;
        RX1_ZERO : in  std_logic;
        RX2_ONE  : in  std_logic;
        RX2_ZERO : in  std_logic;

        IRQ      : out std_logic
    );
end a429_ip_aieb;

architecture rtl of a429_ip_aieb is

    signal tx_one, tx_zero, tx_hs : std_logic_vector(1 downto 0);
    signal rx_one, rx_zero        : std_logic_vector(1 downto 0);

begin

    core : entity work.a429_apb
        generic map (
            CLK_HZ => 100_000_000,
            NUM_TX => 2,
            NUM_RX => 2,
            TX_AW  => 5,        -- TX FIFO: 32 words per channel
            RX_AW  => 6,        -- RX FIFO: 64 words per channel
            FILT   => 16        -- receiver glitch filter: 16 clocks = 160 ns
        )
        port map (
            pclk      => PCLK,
            presetn   => PRESETN,
            psel      => PSEL,
            penable   => PENABLE,
            pwrite    => PWRITE,
            paddr     => PADDR,
            pwdata    => PWDATA,
            prdata    => PRDATA,
            pready    => PREADY,
            pslverr   => PSLVERR,
            tx_one_o  => tx_one,
            tx_zero_o => tx_zero,
            tx_hs_o   => tx_hs,
            rx_one_i  => rx_one,
            rx_zero_i => rx_zero,
            irq_o     => IRQ
        );

    TX1_ONE  <= tx_one(0);
    TX1_ZERO <= tx_zero(0);
    TX1_SLP  <= tx_hs(0);
    TX2_ONE  <= tx_one(1);
    TX2_ZERO <= tx_zero(1);
    TX2_SLP  <= tx_hs(1);

    rx_one  <= RX2_ONE  & RX1_ONE;
    rx_zero <= RX2_ZERO & RX1_ZERO;

end rtl;
