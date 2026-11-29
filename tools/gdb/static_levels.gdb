set pagination off
set confirm off
target extended-remote localhost:61234
monitor reset
break UartLive_Poll
continue
finish
delete
set g_uart_live.enable = 0
set g_spi_live.enable = 0
set *(unsigned*)0x40020400 = ((*(unsigned*)0x40020400) & ~((3u<<26)|(3u<<30))) | (1u<<26) | (1u<<30)
set *(unsigned*)0x40020418 = (1u<<13) | (1u<<15)
set *(unsigned*)0x40021018 = (1u<<7) | (1u<<9) | (1u<<(8+16)) | (1u<<(10+16))
set *(unsigned*)0x4002040C = ((*(unsigned*)0x4002040C) & ~(3u<<28)) | (1u<<28)
printf "  PB13 SCK=%d  PB15 MOSI=%d  PE7 CS1=%d  PE8 CS2=%d  PE9 CS3=%d  PE10 MR=%d\n", ((*(unsigned*)0x40020414)>>13)&1, ((*(unsigned*)0x40020414)>>15)&1, ((*(unsigned*)0x40021014)>>7)&1, ((*(unsigned*)0x40021014)>>8)&1, ((*(unsigned*)0x40021014)>>9)&1, ((*(unsigned*)0x40021014)>>10)&1
printf "  PB14 MISO (STM32 pull-up acik) okunan=%d\n", ((*(unsigned*)0x40020410)>>14)&1
detach
quit
