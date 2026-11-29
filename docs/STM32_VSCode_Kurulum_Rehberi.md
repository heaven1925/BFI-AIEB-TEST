# STM32F407G-DISC + VS Code: Kurulum, Flash ve Debug Rehberi

Bu rehber BFI-AIEB kart testlerine başlamadan önce VS Code üzerinde STM32 geliştirme ortamını ayağa kaldırmak içindir. Hedef: LED blink kodunu derlemek, karta yüklemek ve debug'a girmek.

Yöntem, paylaştığınız ST videosundaki akıştır: **STM32CubeMX (pin/clock ayarı + kod üretimi) → CMake projesi → VS Code "STM32Cube for Visual Studio Code" eklentisi (derleme, flash, debug)**.

> Not: Videonun içeriğini izleyemedim, yalnızca başlığına ulaşabildim ("Get started with STM32Cube for VS Code: from installation to debugging", STMicroelectronics). Aşağıdaki adımlar ST'nin resmi dokümanı ve forum yazılarına dayanıyor. Eklenti sürümleri arasında menü isimleri biraz değişebiliyor; ekranda farklı bir isim görürseniz bana yazın.

---

## 1. Bilgisayarınızdaki mevcut durum

26.11.2026 tarihinde kontrol ettim:

| Araç | Durum | Yorum |
|---|---|---|
| VS Code | Kurulu | |
| STM32CubeMX | Kurulu (`C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeMX`) | Sürümü 6.11 veya üstü olmalı (CMake çıktısı için). Help → About'tan bakın. |
| STM32F4 firmware paketi | **Yok** | CubeMX ilk kod üretiminde kendisi indirir (~700 MB). |
| arm-none-eabi-gcc / gdb | Kurulu (Arm GNU Toolchain 12.2) | ST eklentisi kendi derleyicisini de indirir; ikisi çakışmaz. |
| CMake | Kurulu (4.2.1) | |
| Ninja | **Yok** | ST eklentisi kendi paketinden getirir. |
| ST-LINK GDB server / STM32CubeProgrammer | **Yok** | ST eklentisi kendi paketinden getirir. |
| ST-LINK USB sürücüsü | Bulunamadı | Kart takılınca kontrol edeceğiz (Bölüm 4). |
| VS Code: C/C++ (`ms-vscode.cpptools`) | Kurulu | |
| VS Code: CMake Tools (`ms-vscode.cmake-tools`) | Kurulu | |
| VS Code: STM32Cube eklentisi | **Yok** | Kurulacak (Bölüm 2). |

Özet: eksik olan tek şey ST'nin VS Code eklentisi. Gerisini eklenti kendisi indiriyor.

---

## 2. Yüklenecek VS Code eklentisi

Tek bir eklenti paketi yeterli:

**STM32Cube for Visual Studio Code** — yayıncı: STMicroelectronics, kimlik: `stmicroelectronics.stm32-vscode-extension`

Kurulum (ikisinden biri):

- VS Code → Extensions (`Ctrl+Shift+X`) → "STM32Cube" arayın → yayıncısı **STMicroelectronics** olanı Install edin.
- veya terminalden:

  ```powershell
  code --install-extension stmicroelectronics.stm32-vscode-extension
  ```

Bu bir "extension pack"tir; bağımlı ST eklentilerini (proje yöneticisi, debug, bundle yöneticisi vb.) kendisi kurar. Kurulumdan sonra:

1. VS Code'u yeniden başlatın.
2. Sol kenar çubuğunda STM32Cube simgesi çıkar.
3. İlk proje kurulumunda eklenti gerekli araç paketlerini ("bundle": GCC, CMake, Ninja, ST-LINK GDB server, CubeProgrammer) internetten indirir. Birkaç dakika sürebilir, sağ alttaki bildirimleri takip edin. Kurumsal proxy/antivirüs indirmeyi engellerse haber verin.

Eklenti sürümü 3.x olmalı. Eski 2.x sürümleri ayrıca STM32CubeCLT kurulumu isterdi; 3.x'te buna gerek yok.

Kurmanıza **gerek olmayanlar**: Cortex-Debug, OpenOCD, STM32CubeIDE, STM32CubeCLT. (Cortex-Debug + OpenOCD yalnızca ST eklentisinde sorun yaşarsak B planıdır.)

---

## 3. Kart hakkında bilmeniz gerekenler (STM32F407G-DISC1)

| Konu | Bilgi |
|---|---|
| MCU | STM32F407VGT6, Cortex-M4F, 1 MB Flash, 168 MHz'e kadar |
| Programlayıcı | Kart üstü ST-LINK/V2 (DISC1 revizyonunda V2-A), SWD |
| USB bağlantısı | **CN1 (mini-B)** — ST-LINK tarafı. CN5 (micro-B) kullanıcı USB'sidir, programlama yapmaz. |
| CN3 jumperları | İkisi de **takılı** olmalı (ST-LINK kart üstü MCU'ya bağlanır). |
| Kristal | HSE 8 MHz |
| LED'ler | PD12 yeşil, PD13 turuncu, PD14 kırmızı, PD15 mavi |
| Kullanıcı butonu | PA0 |
| Lojik seviye | 3.3 V (çoğu pin 5 V toleranslı, ama çıkış 3.3 V) |

İleride SPI/UART pinlerini seçerken dikkat: Discovery'de bazı pinler kart üstü çiplere bağlıdır. Örnekler: PA5/PA6/PA7 (SPI1) ivmeölçere, PB6/PB9 ve PC7/PC10/PC12 ses codec'ine, PA9/PA11/PA12 USB'ye, PE3 ivmeölçer CS'ine gider. Pin seçimini asıl projeye geçerken birlikte yapacağız.

---

## 4. Kartı bağlama ve sürücü kontrolü

1. Mini-B USB kabloyu CN1'e takın. Kırmızı güç LED'i (LD2) ve ST-LINK LED'i (LD1) yanmalı.
2. Aygıt Yöneticisi'ni açın. "Evrensel Seri Veri Yolu aygıtları" altında **STM32 STLink** görünmeli.
3. Sarı ünlemli "STM32 STLink" veya "Bilinmeyen aygıt" görürseniz ST sitesinden **STSW-LINK009** sürücüsünü kurun.
4. Kartta fabrika demosu varsa 4 LED sırayla yanıp söner; bu normal.

Sadece şarj kablosu (data hattı olmayan) kullanmak en sık yapılan hatadır; aygıt hiç görünmüyorsa önce kabloyu değiştirin.

---

## 5. CubeMX ile proje oluşturma (LED blink için)

1. STM32CubeMX'i açın → **File → New Project**.
2. **Board Selector** sekmesi → `STM32F407G-DISC1` arayın → seçin → **Start Project**.
3. "Initialize all peripherals with their default Mode?" sorusuna **No** deyin. (Yes derseniz USB host, I2S, ses codec'i gibi ihtiyacımız olmayan her şey açılır ve proje gereksiz büyür.)
4. **Pinout & Configuration**:
   - `PD12`, `PD13`, `PD14`, `PD15` pinlerine tıklayın → **GPIO_Output** (board seçildiği için zaten LD4/LD3/LD5/LD6 etiketiyle gelebilir).
   - **System Core → SYS → Debug: Serial Wire**. Bu çok önemli; SWD pinlerini (PA13/PA14) debug için ayırır.
   - **System Core → RCC → HSE: Crystal/Ceramic Resonator**.
5. **Clock Configuration**: HSE = 8 MHz, PLL Source = HSE, HCLK kutusuna `168` yazıp Enter'a basın; CubeMX çarpanları kendisi çözer.
6. **Project Manager → Project**:
   - Project Name: `blink`
   - Project Location: `C:\Users\atakan\Desktop\BFI-AIEB-TEST\firmware`
   - **Toolchain / IDE: CMake**
   - Default Compiler/Linker: **GCC** (seçenek görünüyorsa)
7. **Project Manager → Code Generator**:
   - "Copy only the necessary library files" seçili olsun.
   - "Generate peripheral initialization as a pair of '.c/.h' files per peripheral" işaretleyin (asıl projede SPI/UART dosyaları ayrı olur, okunaklı kalır).
8. **GENERATE CODE**. İlk seferde F4 firmware paketini indirmek ister, onaylayın.

Toolchain listesinde "CMake" yoksa CubeMX sürümünüz eskidir; Help → Check for Updates ile güncelleyin.

Sonuçta şu yapı oluşur:

```
firmware/blink/
├── blink.ioc              ← CubeMX proje dosyası (pin ayarı değişince bunu açarsınız)
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/                 ← toolchain ve CubeMX'in ürettiği CMake dosyaları
├── Core/Inc, Core/Src     ← main.c, gpio.c, kesme dosyaları
├── Drivers/               ← HAL ve CMSIS
├── startup_stm32f407xx.s
└── STM32F407XX_FLASH.ld   ← linker script
```

**Altın kural:** Kendi kodunuzu yalnızca `/* USER CODE BEGIN ... */` ile `/* USER CODE END ... */` arasına yazın. CubeMX'te pin değiştirip tekrar "Generate Code" dediğinizde bu blokların dışındaki her şey silinir.

Blink için `Core/Src/main.c` içindeki `while (1)` döngüsüne:

```c
/* USER CODE BEGIN WHILE */
while (1)
{
  HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_12);
  HAL_Delay(500);
  /* USER CODE END WHILE */
```

---

## 6. VS Code'da projeyi açma ve derleme

1. VS Code → **File → Open Folder** → `firmware/blink` klasörünü açın. (CMakeLists.txt'nin olduğu klasör kök olmalı.)
2. Sağ altta "Bu klasörü STM32Cube projesi olarak yapılandırmak ister misiniz?" benzeri bir bildirim çıkar → **Yes**. Kaçırırsanız: sol kenardaki STM32Cube simgesi → **Setup STM32Cube project(s)**.
3. Açılan Project Setup sekmesinde Board/Device olarak `STM32F407VGTx` (veya DISC1 kartı) seçili olduğunu doğrulayın ve kaydedin.
4. CMake Tools bir "preset" sorar → **Debug** seçin.
5. Derleme: alt durum çubuğundaki **Build** düğmesi veya `F7`.
6. Başarılıysa `build/Debug/blink.elf` oluşur ve terminalde Flash/RAM kullanım tablosu görünür.

---

## 7. Flash'lama ve debug

### Debug yapılandırması (bir kez)

1. Sol kenarda **Run and Debug** (`Ctrl+Shift+D`) → "create a launch.json file".
2. Listeden **STM32Cube: STM32 Launch ST-Link GDB Server** seçin.
3. `.vscode/launch.json` oluşur; içinde `"type": "stlinkgdbtarget"` olan bir kayıt bulunur. Genellikle hiçbir şeyi değiştirmeniz gerekmez.

### Debug'a girme

- `F5`'e basın. Sırayla şunlar olur: proje derlenir → ST-LINK GDB server başlar → kod karta **yüklenir (flash)** → program `main()` başında durur.
- Yani debug başlatmak aynı zamanda flash'lamaktır; ayrı bir yükleme adımı gerekmez.

| Tuş | İşlev |
|---|---|
| `F5` | Başlat / devam et |
| `F10` | Adım at (fonksiyonun içine girme) |
| `F11` | Fonksiyonun içine gir |
| `Shift+F11` | Fonksiyondan çık |
| `F9` | Satıra breakpoint koy/kaldır |
| `Ctrl+Shift+F5` | Yeniden başlat |
| `Shift+F5` | Debug'ı bitir |

Debug sırasında sol panelde işinize yarayacaklar:

- **Variables / Watch**: değişkenleri izleme. Watch'a `hspi1.Instance->SR` gibi ifadeler yazabilirsiniz.
- **Call Stack**: HardFault'a düşerseniz nereden geldiğinizi gösterir.
- **Peripherals (SVD) görünümü**: SPI, USART, GPIO registerlarını bit bit gösterir. HI-3593 ve RS422 testlerinde en çok bunu kullanacağız.
- **Memory** ve **Disassembly** görünümleri.

`Shift+F5` ile debug'dan çıktığınızda kod kartta kalır; karta reset atınca (siyah buton) kendi başına çalışır.

### Debug'sız, sadece yükleme

Eklentinin indirdiği STM32CubeProgrammer ile yapılır. Hangi menüden tetiklendiği sürüme göre değiştiği için bunu eklentiyi kurduktan sonra birlikte bakıp projeye bir "Flash" task'ı (`.vscode/tasks.json`) olarak ekleyeceğim; böylece `Ctrl+Shift+B` ile tek tuşta yüklenir.

---

## 8. Sık karşılaşılan sorunlar

| Belirti | Olası neden / çözüm |
|---|---|
| "No ST-LINK detected" | Kablo CN5'e takılı (CN1 olmalı), şarj kablosu, sürücü eksik, CN3 jumperları çıkmış. |
| "Target not found / Cannot connect to target" | CubeMX'te SYS → Debug "Serial Wire" seçilmemiş ve önceki kod SWD pinlerini kapatmış. Çözüm: BOOT0'ı VDD'ye jumperlayıp reset atın, bağlanıp silin; ya da "connect under reset" modu. |
| ST-LINK firmware eski uyarısı | Eklenti/CubeProgrammer güncelleme önerir; kabul edin. |
| GDB server başlamıyor, timeout | Bundle indirmesi yarım kalmış olabilir. VS Code'u yeniden başlatıp Setup'ı tekrarlayın; Output panelinde "STM32Cube" kanalına bakın. |
| "Setup STM32Cube project" başarısız | Açılan klasör CMakeLists.txt'nin olduğu klasör değil, veya CubeMX'te Toolchain "CMake" seçilmemiş. |
| Build'de `ninja` bulunamadı | Eklenti bundle'ları henüz inmemiş; kurulum bildirimlerinin bitmesini bekleyin. |
| LED yanmıyor ama debug çalışıyor | Yanlış port/pin (LED'ler **GPIOD** 12–15), ya da kod USER CODE bloğunun dışına yazılıp yeniden üretimde silinmiş. |
| CubeMX'te değişiklik sonrası kodum kayboldu | USER CODE blokları dışına yazılmış. |

---

## 9. Sıradaki adımlar (ilk planlama; güncel durum için Bölüm 10)

1. Eklentiyi kurun (Bölüm 2), CubeMX sürümünü kontrol edin.
2. Kartı bağlayın, Aygıt Yöneticisi'nde ST-LINK'i doğrulayın (Bölüm 4).
3. Bana haber verin: blink projesini birlikte üretip derleyecek, yükleyecek ve debug'a gireceğiz.
4. Blink çalıştıktan sonra asıl işe geçiş:
   - HI-3593 × 3: SPI + 3 ayrı CS (GPIO), register okuma/yazma testi.
   - SN65 RS422 × 2: iki UART ile loopback/karşılıklı haberleşme testi.
   - Pin seçimi için `docs/5001-K-AIEB-ConnectorPinSelection_Guncel.docx` dosyasını ve Discovery'nin boş pinlerini birlikte eşleştireceğiz.

## 10. Uygulamalı: `aieb_test` projesinde ilk debug

Bu bölüm bu klasördeki gerçek kurulumu anlatır. Yukarıdaki genel adımlardan farkı: debug ayarları elle yazılmış hazır bir [launch.json](../.vscode/launch.json) ile geliyor, "Setup STM32Cube project" adımına gerek yok.

### Hazır olanlar

| Dosya | Görevi |
|---|---|
| `firmware/aieb_test/aieb_test.ioc` | CubeMX projesi (pinler, saat, SPI2, USART2/3) |
| `firmware/aieb_test/Core/Src/main.c` | CubeMX'in ürettiği ana dosya; turuncu LED kalp atışı eklendi |
| `firmware/aieb_test/App/` | HI-3593 sürücüsü ve AIEB test kodu (CubeMX bu klasöre dokunmaz) |
| `firmware/aieb_test/STM32F407.svd` | Peripheral register görünümü için tanım dosyası |
| `.vscode/tasks.json` | Derleme / yükleme görevleri |
| `.vscode/launch.json` | "AIEB Test: Debug (ST-LINK)" debug yapılandırması |

### Derleme

- `Ctrl+Shift+B` → **aieb_test: derle**.
- Çıktı: `firmware/aieb_test/build/Debug/aieb_test.elf`. Terminalde FLASH/RAM kullanım tablosu görünür.
- Yalnızca yüklemek (debug'sız) için: `Ctrl+Shift+P` → "Tasks: Run Task" → **aieb_test: derle ve yukle (debug'siz)**.

### Debug'a girme

1. `main.c` dosyasını açın.
2. Sol kenarda **Run and Debug** (`Ctrl+Shift+D`) → üstteki listeden **AIEB Test: Debug (ST-LINK)** seçin.
3. `F5`. Sırasıyla: derlenir → ST-LINK GDB server başlar → kod yüklenir → program `main()` başında (`HAL_Init();` satırında) durur. Satır sarı ile vurgulanır.

### İlk debug alıştırması

1. **Adım adım ilerleyin:** `F10` ile `HAL_Init`, `SystemClock_Config`, `MX_GPIO_Init` satırlarını geçin. `F11` ile örneğin `MX_SPI2_Init()` içine girip `Shift+F11` ile çıkın.
2. **Breakpoint koyun:** `g_loop_count++;` satırının solundaki boşluğa tıklayın (kırmızı nokta) veya satırdayken `F9`. `F5` ile devam edin; her döngüde burada durur. Her `F5`'te turuncu LED'in durum değiştirdiğini görürsünüz.
3. **Değişken izleyin:** Sol paneldeki **Watch** bölümüne `+` ile şunları ekleyin:
   - `g_loop_count`: her durakta 1 artar.
   - `g_run_aieb_test`
   - `g_aieb`: test sonuçları (açılır ağaç olarak).
4. **Değişken değiştirin:** Watch'ta `g_run_aieb_test` üzerine çift tıklayıp `1` yazın, `F5`. Bir sonraki döngüde AIEB testi bir kez çalışır ve sonuçlar `g_aieb` içine dolar. (AIEB kartı bağlı değilken SPI sonuçları başarısız çıkar; bu beklenen durumdur.)
5. **Register'lara bakın:** Debug panelinde **Peripherals / Registers** görünümünden `GPIOD → ODR` (LED'ler), `SPI2 → CR1/SR`, `USART2 → BRR/SR` registerlarını bit bit görebilirsiniz.
6. **Breakpoint olmadan izleme:** Live Watch açık; program çalışırken (`F5` ile devam ettikten sonra) değişkenler saniyede 4 kez güncellenir.
7. **Bitirme:** `Shift+F5`. Kod kartta kalır ve çalışmaya devam eder.

### Kodu yeniden üretirken (CubeMX)

- `.ioc` dosyasını CubeMX'te açıp değiştirip **GENERATE CODE** dediğinizde `CMakeLists.txt` (kök) korunur, `App/` klasörüne dokunulmaz.
- `main.c` içindeki eklemeler `USER CODE BEGIN/END` blokları içinde olduğu için korunur. Bu blokların dışına kod yazmayın.

### Bu projeye özgü notlar

- **ST-LINK firmware uyarısı:** GDB server "ST-LINK firmware update available" diyor (kartta V2J39M27 var). Zorunlu değil. Güncellemek isterseniz: `%LOCALAPPDATA%\stm32cube\bundles\stlink-upgrader\` altındaki aracı çalıştırın, kart takılıyken "Open in update mode" → "Upgrade".
- **Derleyici:** Proje sisteminizdeki Arm GNU Toolchain 12.2'yi kullanıyor (ST'nin derleyici paketi kurulu değil). Sorun çıkarmıyor.
- **Ninja:** ST eklentisinin indirdiği Ninja kullanılıyor; yolu `tasks.json` içinde tanımlı. Eklenti Ninja'yı güncellerse yoldaki sürüm numarasının (`1.13.2+st.1`) güncellenmesi gerekir.

## Kaynaklar

- [ST videosu: Get started with STM32Cube for VS Code](https://www.youtube.com/watch?v=aWMni01XGeI)
- [ST resmi doküman: First project creation](https://dev.st.com/stm32cube-docs/stm32cubeide-vscode/1.0.1/en/docs/markup/getting_started/first_project_creation.html)
- [ST resmi doküman: Debug](https://dev.st.com/stm32cube-docs/stm32cubeide-vscode/1.0.1/en/docs/markup/development/debug.html)
- [ST Community: Debug configuration (launch.json)](https://community.st.com/t5/stm32-mcus/stm32cubeide-for-vs-code-debug-configuration-launch-json/ta-p/866870)
- [ST Community: CMake integration in STM32CubeMX](https://community.st.com/t5/stm32-mcus/cmake-integration-in-stm32cubemx-and-usage-in-stm32cubeide-for/ta-p/849360)
- [ST Community: How to use VS Code with STM32 microcontrollers](https://community.st.com/t5/stm32-mcus/how-to-use-vs-code-with-stm32-microcontrollers/ta-p/742589)
