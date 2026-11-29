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
echo \n=== 2. #3 TX -> #3 RX2 (digerleri HIZ, 5 deneme / hiz) ===\n
set $t = 0
while $t < 5
  pair 2 2 1 0
  printf "  yuksek hiz deneme %d: %d/4 kelime  (TX TSR once=%02X sonra=%02X)\n", $t+1, $cnt, $tsr_before, $tsr_after
  set $t = $t + 1
end
set $t = 0
while $t < 5
  pair 2 2 1 1
  printf "  dusuk hiz  deneme %d: %d/4 kelime  (TX TSR once=%02X sonra=%02X)\n", $t+1, $cnt, $tsr_before, $tsr_after
  set $t = $t + 1
end
echo \n=== 3. #1 TX -> #3 RX1 ===\n
pair 0 2 0 0
printf "  yuksek hiz: %d/4\n", $cnt
pair 0 2 0 1
printf "  dusuk hiz : %d/4\n", $cnt
echo \n=== 4. TAM DIS LOOPBACK TESTI x3 (beklenen 2 baglanti) ===\n
set var g_a429_ext_expected_links = 2
set $r = &g_a429_ext
set $n = 1
while $n <= 3
  set var g_run_aieb_test = 5
  break A429_Ext_Run
  continue
  finish
  delete
  printf "\n=== CALISMA %d === all_pass=%d SPI_hatasi=%d bulunan baglanti=%d | #1 TX: parite HS/LS=%d/%d HIZ=%d tx_pass=%d | #3 TX: parite HS/LS=%d/%d HIZ=%d tx_pass=%d\n", $n, $r->all_pass, $r->spi_glitches, $r->n_links, $r->parity_hs_ok[0], $r->parity_ls_ok[0], $r->hiz_blocked[0], $r->tx_pass[0], $r->parity_hs_ok[2], $r->parity_ls_ok[2], $r->hiz_blocked[2], $r->tx_pass[2]
  set $k = 0
  while $k < 3
    set $ic = 0
    while $ic < 3
      set $rx = 0
      while $rx < 2
        set $h = &$r->hs[$k][$ic][$rx]
        set $l = &$r->ls[$k][$ic][$rx]
        if ($h->count || $l->count)
          printf "  #%d TX -> #%d RX%d : yuksek hiz %d/4 dogru (gelen %d, ters %d, yabanci %d) | dusuk hiz %d/4 dogru (gelen %d, ters %d, yabanci %d)\n", $k+1, $ic+1, $rx+1, $h->match, $h->count, $h->inverted, $h->foreign, $l->match, $l->count, $l->inverted, $l->foreign
        end
        set $rx = $rx + 1
      end
      set $ic = $ic + 1
    end
    set $k = $k + 1
  end
  set $ic = 0
  while $ic < 3
    set $rx = 0
    while $rx < 2
      if ($r->rx_src[$ic][$rx] == 0xFE)
        printf "  UYARI: #%d RX%d birden fazla vericiden veri aliyor\n", $ic+1, $rx+1
      end
      set $rx = $rx + 1
    end
    set $ic = $ic + 1
  end
  printf "  #3 RX1 rx_pass=%d (kaynak %d) | #3 RX2 rx_pass=%d (kaynak %d)  [kaynak: 0=#1 TX, 2=#3 TX]\n", $r->rx_pass[2][0], $r->rx_src[2][0], $r->rx_pass[2][1], $r->rx_src[2][1]
  set $n = $n + 1
end
detach
quit

