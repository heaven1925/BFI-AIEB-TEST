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
set $buf = (unsigned char*)&g_aieb
echo \n=== 1. SPI SAGLIGI (TSR pull-up / pull-down, saglikli 01/01) ===\n
call HI3593_HardwareReset()
set $spi_ok = 1
set $i = 0
while $i < 3
  set *(unsigned*)0x4002040C = ((*(unsigned*)0x4002040C) & ~(3u<<28)) | (1u<<28)
  set $buf[0] = 0xEE
  call HI3593_ReadReg($i, 0x80, $buf)
  set $up = $buf[0]
  set *(unsigned*)0x4002040C = ((*(unsigned*)0x4002040C) & ~(3u<<28)) | (2u<<28)
  set $buf[0] = 0xEE
  call HI3593_ReadReg($i, 0x80, $buf)
  printf "  #%d: %02X / %02X\n", $i+1, $up, $buf[0]
  if ($up != 1 || $buf[0] != 1)
    set $spi_ok = 0
  end
  set $i = $i + 1
end
set *(unsigned*)0x4002040C = ((*(unsigned*)0x4002040C) & ~(3u<<28))
printf "  SPI: %s\n", $spi_ok ? "TEMIZ" : "BOZUK"
if ($spi_ok == 0)
  detach
  quit
end
echo \n=== 2. #2 DAHILI SELF-TEST (verici mantigi -> alicilar, entegre ici) ===\n
set var g_run_aieb_test = 4
break A429_Loopback_RunAll
continue
finish
delete
printf "  #2: pass=%d | yuksek hiz RX1 %d/8 RX2 %d/8 | dusuk hiz %d/2 %d/2 | ic saat %u kHz\n", g_a429_lb[1].pass, g_a429_lb[1].rx1_match, g_a429_lb[1].rx2_match, g_a429_lb[1].lowspeed_rx1_match, g_a429_lb[1].lowspeed_rx2_match, g_a429_lb[1].est_internal_khz
define setup
  call HI3593_HardwareReset()
  set $i = 0
  while $i < 3
    call HI3593_WriteReg($i, 0x38, 0x04)
    call HI3593_WriteReg($i, 0x10, $arg1)
    call HI3593_WriteReg($i, 0x24, $arg1)
    if ($i == $arg0)
      call HI3593_WriteReg($i, 0x08, $arg1)
    else
      call HI3593_WriteReg($i, 0x08, 0x80 | $arg1)
    end
    call HI3593_Command($i, 0x44)
    set $i = $i + 1
  end
end
define w4
  set $buf[0] = $arg1
  set $buf[1] = $arg2
  set $buf[2] = $arg3
  set $buf[3] = $arg4
  call HI3593_Write($arg0, 0x0C, $buf, 4)
end
# pair: TX, alici IC, 0=RX1/1=RX2, hiz -> $cnt
define pair
  setup $arg0 $arg3
  w4 $arg0 0x12 0x34 0x56 0x78
  w4 $arg0 0xA5 0x5A 0xC3 0x3C
  w4 $arg0 0x7F 0x00 0xFF 0x01
  w4 $arg0 0x80 0x01 0x7E 0x81
  call HI3593_ReadReg($arg0, 0x80, $buf)
  set $tsr_before = $buf[0]
  call HI3593_Command($arg0, 0x40)
  call HAL_Delay(30)
  call HI3593_ReadReg($arg0, 0x80, $buf)
  set $tsr_after = $buf[0]
  if ($arg2 == 0)
    set $sop = 0x90
    set $fop = 0xA0
  else
    set $sop = 0xB0
    set $fop = 0xC0
  end
  set $cnt = 0
  set $ok = 0
  set $guard = 0
  while $guard < 8
    set $buf[0] = 0xEE
    call HI3593_ReadReg($arg1, $sop, $buf)
    if (($buf[0] & 0xC1) != 0)
      loop_break
    end
    call HI3593_Read($arg1, $fop, $buf, 4)
    set $cnt = $cnt + 1
    set $guard = $guard + 1
  end
end
echo \n=== 3. #2 TX -> #3 RX2, diger vericiler HIZ (5 deneme / hiz) ===\n
set $t = 0
while $t < 5
  pair 1 2 1 0
  printf "  yuksek hiz deneme %d: %d/4 kelime  (TX TSR once=%02X sonra=%02X, bek. 00 -> 01)\n", $t+1, $cnt, $tsr_before, $tsr_after
  set $t = $t + 1
end
set $t = 0
while $t < 5
  pair 1 2 1 1
  printf "  dusuk hiz  deneme %d: %d/4 kelime  (TX TSR once=%02X sonra=%02X)\n", $t+1, $cnt, $tsr_before, $tsr_after
  set $t = $t + 1
end
echo \n=== 4. REFERANS: #1 TX -> #3 RX1 ===\n
pair 0 2 0 0
printf "  yuksek hiz: %d/4\n", $cnt
pair 0 2 0 1
printf "  dusuk hiz : %d/4\n", $cnt
echo \n=== 5. #2 kesintisiz gonderim baslatiliyor (#1, #3 HIZ) ===\n
call HI3593_HardwareReset()
call HI3593_WriteReg(0, 0x08, 0x80)
call HI3593_WriteReg(2, 0x08, 0x80)
set var g_a429_flood_lowspeed = 0
set var g_a429_flood_ic = 2
set g_spi_live.enable = 1
set var g_spi_live_reset = 1
detach
quit


