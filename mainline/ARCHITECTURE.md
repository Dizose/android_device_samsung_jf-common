# Архитектура jflte на mainline Linux: железо отдельно от интерфейсов Android

Документ для ветки `mainline-kernel` (ядро 7.2, Android 16 / LineageOS 23.2).
Всё, что ниже названо «фактом», проверено по дереву исходников на 17.12.2026;
путь к файлу указан рядом.

## 1. Коротко

- **Цель:** при выходе Android 17, 18, 19 менять в основном тонкий слой
  адаптеров, а не работу с железом.
- **Три слоя:** ядро (вся специфика микросхем) → наша аппаратная логика без
  Android-интерфейсов → тонкие адаптеры AIDL. Числа и пути — в конфигах,
  а не в коде.
- **Свой HAL пишем только там, где нет общего.** Для большинства функций S4
  на mainline общий HAL уже есть в дереве (AOSP, Lineage, external/).
- **Только AIDL.** В Android 17 уровень FCM 5 удаляется, а от уровня 6
  остаётся только телефония; на уровнях 202404 и выше HIDL нет вообще
  (раздел 3). Mainline-сборку сразу делаем на AIDL с `target-level="202504"`.

## 2. Слои

```
+-----------------------------------------------------------+
| Android framework (system)                 меняет Google  |
+-------------------- AIDL, версии заморожены --------------+
| Слой 3. Адаптеры  mainline/hal/<интерфейс>                |  <- обновляем при новом Android
+-------------------- наш C++ API --------------------------+
| Слой 2. Аппаратная логика  mainline/hw/<подсистема>       |  <- не зависит от версии Android
|         Конфиги (данные)   mainline/config/<подсистема>   |
+-------------------- UAPI Linux ---------------------------+
| Слой 1. Ядро 7.2: драйверы + DTS (Dizose/linux)           |  <- вся специфика микросхем
+-----------------------------------------------------------+
```

Общие компоненты (Mesa, minigbm, drm_hwcomposer, HAL из AOSP и Lineage,
libcamera, v4l2_codec2) занимают слои 2–3, но они не наши: не копируем их
в `device/`, а свои правки к ним держим в `patches/mainline/`, как
`apply-minigbm.sh`.

### Слой 1 — ядро

- Всё, что знает про конкретные микросхемы, живёт в драйверах и DTS.
- Наружу отдаём только стандартные интерфейсы Linux: DRM/KMS, ALSA/ASoC,
  V4L2, IIO, input, power_supply, LED class, backlight, extcon, nl80211,
  HCI, rc/LIRC, thermal. Свой sysfs-файл — только если стандартного нет;
  тогда описываем его здесь.
- Цель — отправлять драйверы в upstream Linux: принятое дальше
  поддерживается без нас.

### Слой 2 — `hw/`: аппаратная логика

- Обычные C++ библиотеки. **Нельзя:** типы AIDL/HIDL, binder, заголовки
  `android/hardware/*`. **Можно:** libc, libbase, liblog, tinyalsa,
  libaudioroute и т. п.
- API на своих типах (структуры, enum), не на типах Android.
- Пути `/sys`, `/dev`, номера, калибровки берём из конфигов.
- Библиотека проверяется без фреймворка Android: host-тестом или на
  postmarketOS с тем же ядром.

### Слой 3 — `hal/`: адаптеры

- Один каталог — один интерфейс Android (`hal/vibrator`, `hal/audio` …).
- Адаптер только переводит типы AIDL в API слоя 2 и обратно. В нём нет путей
  sysfs, ioctl и «магических» чисел.
- У каждого HAL свой VINTF-фрагмент (`vintf_fragments` в Android.bp),
  поэтому HAL включается и выключается независимо.
- Новая версия интерфейса — новый адаптер рядом со старым. Старый удаляем,
  когда его версию уберут из матрицы совместимости.

### Готовые примеры в нашем дереве

- **Телефония на 3.4:** блоб qcril (старый RIL API) работает как есть, а
  `ril/libril` + `ril/rild` отдают его наружу как AIDL radio
  (`ril/rild/android.hardware.radio.jf.xml`: radio.config/data/messaging/
  modem/network/sim/voice). Это и есть «новый интерфейс поверх старого
  рабочего HAL».
- **Графика на mainline:** ни строчки своего HAL. Mesa (freedreno) +
  minigbm + drm_hwcomposer поверх DRM ядра.

## 3. Что Google меняет между версиями (факты из дерева Android 16)

Android проверяет VINTF-манифест устройства по матрице совместимости
своего уровня FCM (Framework Compatibility Matrix). Устройство объявляет
уровень в `manifest.xml` (`target-level`).

| Уровень FCM | Android | HIDL в матрице | Android 16 | Android 17 (подготовлено в дереве) |
|---|---|---|---|---|
| 5 | 11 | да | поддерживается | **удалён** |
| 6 | 12 | да | поддерживается | только телефония: HIDL radio 1.6, ISap 1.2, radio.config 1.1/1.3 |
| 7 | 13 | часть HAL | поддерживается | поддерживается |
| 8 | 14 | мало (audio, bluetooth, mapper, media.c2/omx…) | поддерживается | поддерживается |
| 202404 | 15 | **нет** | поддерживается | поддерживается |
| 202504 | 16 | **нет** | поддерживается | поддерживается |
| 202604 | 17 | **нет** | — | поддерживается |

Источники: `hardware/interfaces/compatibility_matrices/Android.bp`
(списки `SYSTEM_MATRIX_DEPS_A16` и `SYSTEM_MATRIX_DEPS_A17`, комментарий
«We drop support for FCM 5 from Android R and drop support for HALs in FCM
6 from Android S») и `compatibility_matrix.6.android17.xml`. Набор для
Android 17 включается флагом `RELEASE_AIDL_USE_UNFROZEN`, то есть это
подготовка, и в финальном Android 17 может что-то измениться.

**Что это значит для нас.** Общий `manifest.xml` объявляет
`target-level="5"` и HIDL: audio 6.0, audio.effect 6.0, bluetooth 1.1,
camera.provider 2.4, configstore 1.1, contexthub 1.0, drm 1.0, gnss 1.0,
keymaster 3.0, light 2.0, media.omx 1.0, renderscript 1.0, soundtrigger
2.0, tetheroffload.config 1.0, vr 1.0. В отдельных фрагментах ещё nfc 1.0,
sensors 1.0, power 1.1, health 2.0, usb 1.0, а в
`manifest_legacy_graphics.xml` — allocator 2.0, composer 2.1, mapper 2.0,
memtrack 1.0. В Android 17 устройство с уровнем 5 проверку VINTF не
пройдёт.

**Как меняются интерфейсы AIDL.** Версии интерфейса замораживаются, а
матрица перечисляет допустимый диапазон (например, power 5–6). Через
несколько релизов нижнюю версию убирают. Тогда достаточно поднять версию
адаптера, а слой 2 не трогать.

## 4. HAL: что берём готовым, что пишем сами

Версии — допустимые в Android 16 (`compatibility_matrix.202504.xml`).
Драйверы — по DTS `qcom-apq8064-samsung-jflte.dts` и исходникам ядра.

| Функция | Интерфейс (версии) | Ядро 7.2 → интерфейс Linux | Готовая реализация | Наша работа | Состояние |
|---|---|---|---|---|---|
| Композиция экрана | composer3 (4) | msm mdp4 + DSI + panel-samsung-magna-octa → DRM/KMS | drm_hwcomposer (`external/drm_hwcomposer`) | разобрать EINVAL при атомарном коммите | запускается, коммиты отклоняются |
| Буферы | allocator (1–2) + mapper (stable-C) | msm GEM, dma-buf | minigbm, backend msm (`external/minigbm`) | патч `apply-minigbm.sh` | работает |
| OpenGL ES | не HAL (EGL/GLES) | adreno a3xx → render node DRM | Mesa 26.3.2 freedreno | сборка meson | работает: `ro.hardware.egl=mesa`, SurfaceFlinger жив |
| Vulkan | не HAL | — | нет: turnip только для Adreno 6xx+ | — | недоступно |
| Подсветка, светодиод | light (2) | панель → `/sys/class/backlight`; an30259a → `/sys/class/leds/{red,green,blue}:status` | Lineage `hardware/lineage/interfaces/light` (ищет ровно эти имена) | ничего | в сборке; на телефоне не проверен |
| Вибромотор | vibrator (1–3) | max77693-haptic → input FF | нет общего для FF | маленький свой: `hw/vibrator` (EV_FF) + `hal/vibrator` | написан (IVibrator V3, Android 16 и 17), собирается; на телефоне не проверен |
| Батарея, зарядка | health (3–4) | max17048 (`max17040_battery`), max77693-charger → power_supply | AOSP `hardware/interfaces/health/aidl/default` | ничего | сервис запущен |
| Производительность | power (5–6) | cpufreq (schedutil), devfreq GPU | Lineage `power-libperfmgr` | `config/power/powerhint.json` | пока AOSP example (без подсказок), libperfmgr — позже |
| Температура | thermal (3) | tsens → thermal zones; NTC → hwmon | кандидат: `hardware/google/pixel/thermal` (JSON) или пример AOSP | конфиг, проверить сборку на 32 бита | нет |
| USB | usb (1–3), usb.gadget (1) | ChipIdea (`ci_hdrc.0`), configfs gadget, max77693-muic → extcon | AOSP usb/gadget + штатный `init.usb.configfs.rc` | перевести adb из нашего rc на штатную схему configfs (adb/MTP) | adb работает с v10 |
| Датчики | sensors (2–3) | sensorhub SSP (`samsung-ssp-i2c`) → IIO: accel, gyro, magn, light, prox, pressure, temp, humidity | AOSP AIDL multihal + IIO-субHAL из `device/google/trout/hal/sensors/2.1` | `config/sensors` (список, ориентация), возможно доработки субHAL | нет |
| Звук | audio.core (1–3), effect (1–3) | wcd9310 (Tabla) по SLIMbus + карта `apq8064-tabla` → ALSA | AOSP `hardware/interfaces/audio/aidl/default` (ALSA через tinyalsa) + libaudioroute | `hw/audio`: маршрутизация (динамик/наушники/микрофоны) + новый `mixer_paths` под имена контролов mainline | драйвер есть, не проверено; eS325 в DTS нет |
| Wi-Fi | supplicant (3–4), hostapd (2–3); вендорного HAL wifi нет | brcmfmac (BCM4335, SDIO, модуль) → nl80211; питание WLAN_EN через ПЛИС ice4 | wpa_supplicant/hostapd (nl80211, без частной библиотеки bcmdhd) + wificond. Без `android.hardware.wifi` фреймворк сам берёт `wlan0` (`WifiNative`, `handleIfaceCreationWhenVendorHalNotSupported`); с `libwifi-hal-fallback` AIDL HAL поднимается без единого чипа | `wifi.mk`: битстрим ice4 в ramdisk, прошивка и nvram в `/vendor/firmware/brcm`, MAC из `/efs`, автозагрузка модулей (`ueventd.rc`) | подготовлено, не подключено; на v11 ice4 не загрузился (нет `samsung/ice4.bin`), SDIO-карта не включалась |
| Bluetooth | bluetooth (1) | hci_bcm (BCM4335A0, serdev UART) → HCI-сокет | AOSP AIDL default (HCI user channel, `net_bluetooth_mgmt.cpp`) | прошивка `.hcd` | нет |
| NFC | nfc (1–2) | bcm2079x → символьное устройство (как на 3.4) | ядро HAL Broadcom уже в `jf-common/nfc` (сейчас HIDL 1.0) | `hal/nfc`: AIDL-адаптер поверх существующего ядра HAL | нет |
| Камера | camera.provider (1–3) | msm8960-camss → обычный V4L2: один `/dev/videoN`, датчики — subdev, камера выбирается media-ссылкой. Тыл: ISP M10MO, NV21 1440×1080, 30 к/с. Фронт: s5k6b2yx, сырой SGRBG10P или NV12 через VFE | libcamera (simple-конвейер знает `qcom-camss`) + её модуль HAL3 + Lineage AIDL CameraProvider (`hw_get_module`); сравнение вариантов — в 4.1 | добавить simple-конвейер и soft ISP в сборку libcamera, `camera_hal.yaml` | автор снимал в Plasma (postmarketOS); в Android не проверено |
| Видео | media.c2 (1) | msm8960-vidc (H.264, кодер и декодер) → V4L2 M2M | `external/v4l2_codec2` + программные `c2.android.*` | `config/media/media_codecs.xml` | нет |
| Телефония | radio.* (3–4) | MDM9215 по HSIC (`qcom_ext_mdm`); в DTS `usb2` и `modem` отключены (-EBUSY) → QMI (qmi_wwan, cdc-wdm) | вариант А: наш rild + блоб qcril + qmuxd через мост к `/dev/cdc-wdmN` (гипотеза, проверить); вариант Б: свой RIL на QMI | `hw/modem`: загрузка MDM (Sahara по HSIC), транспорт QMI; больше всего своего кода | ядро не готово |
| GPS | gnss (2–6) | через модем (QMI LOC) | `jf-common/gps` (Qualcomm loc_api, сейчас HIDL 1.0) | `hal/gnss`: AIDL-адаптер; транспорт общий с телефонией | ждёт модем |
| ИК-пульт | ir (1) | FPGA ice4 пока только расширитель GPIO, ИК-передачи нет | Lineage `ir` (`/dev/lirc0`) | драйвер ядра (rc-core/LIRC) | нет |
| Ключи, блокировка | keymint (1–4), gatekeeper (1) | TrustZone (QSEE) в mainline нет | AOSP `security/keymint/aidl/default`, `gatekeeper-service.nonsecure` | ничего | программные, без аппаратной защиты ключей |
| DRM-медиа | drm (1) | — | AOSP ClearKey (AIDL) | — | — |
| Lineage: LiveDisplay, Touch | vendor.lineage.* | mDNIe нет; тачкнопки → `/sys/class/input/*/inhibited` | Night Light через SurfaceFlinger | маленький адаптер Touch | необязательно |

Не переносим на mainline: configstore, contexthub, vr, renderscript,
soundtrigger, memtrack. Это заглушки или устаревшие HAL: в матрицах 202404+
их либо нет, либо Android работает без них.

### 4.1 Камера: какой HAL ставить поверх V4L2

Что отдаёт ядро (`drivers/media/platform/qcom/msm8960-camss.c`, DTS):

- **Тыл.** Fujitsu M10MO — это сам ISP: экспозицию, баланс белого и фокус
  он считает внутри. Наружу идёт готовый NV21 1440×1080, 30 к/с. Съёмки в
  полном разрешении (JPEG из ISP) драйвер пока не отдаёт.
- **Фронт.** S5K6B2YX — «сырой» датчик: экспозицией и усилением управляет
  userspace (`V4L2_CID_EXPOSURE`, `V4L2_CID_ANALOGUE_GAIN`). Выход — сырой
  SGRBG10P или NV12 через VFE, но с временным фиксированным балансом белого.
  Значит, для фронта нужен 3A (автоэкспозиция и баланс белого) в userspace.
- **Обе камеры** висят на одном `/dev/videoN`. Камера выбирается включением
  media-ссылки датчик → video; пока идёт поток, переключение даёт `-EBUSY`.
  Ориентация задана в DTS (`orientation`: 1 — тыл, 0 — фронт; `rotation`
  270 и 90).

Готовые HAL поверх V4L2, которые есть в дереве:

| Вариант | Что подходит | Что мешает |
|---|---|---|
| AOSP External Camera (`hardware/interfaces/camera/provider/default`, уже AIDL) | адаптер не нужен | на входе принимает только MJPEG и Z16 (`kSupportedFourCCs`), наш NV21/NV12 не примет; камеры объявляет «внешними» (`LENS_FACING_EXTERNAL`); media-ссылки не переключает; 3A нет |
| libhardware `camera.v4l2` (`hardware/libhardware/modules/camera/3_4`, HAL3) | принимает NV21; обёртка — Lineage AIDL CameraProvider | тоже «внешние» камеры, media-ссылки не переключает, 3A нет; код давно не развивается |
| libcamera (`external/libcamera`, simple-конвейер) | знает `qcom-camss` по имени; сам включает нужную media-ссылку; берёт ориентацию из DTS (будут нормальные «фронт» и «тыл»); soft ISP с AE/AWB для фронта; JPEG делает в HAL; сборка AOSP уже рассчитана на minigbm (`minigbm_allocator.cpp`), как и наша графика | в `Android.bp` AOSP simple-конвейер и soft ISP не собираются, их надо добавить (патч в `patches/mainline/`); путь IPA прописан под `lib64`, на 32 бита поправить |

**Выбор — libcamera.** Это один HAL для обеих камер, включая «сырой»
фронт, и он правильно сообщает Android, где фронт и где тыл. Первые два
варианта годятся разве что для быстрой проверки тыла: M10MO сам делает 3A,
и NV21 ему не мешает. Но для этого их пришлось бы патчить (формат на входе,
направление камеры, media-ссылки), то есть фактически поддерживать свою
версию.

### 4.2 Состояние набора HAL (18.12.2026)

- `manifest.xml` mainline: `target-level="202504"`, пустой; у сборки своя пустая
  `compatibility_matrix.xml`. Проверка `m check-vintf-all` проходит.
- В сборку на 7.2 больше не попадают HIDL-HAL ядра 3.4 (условия
  `JF_MAINLINE_KERNEL` в `jf-common.mk`), а также OMX и CAS 1.2 из
  `base_vendor.mk` (переключатели в `lineage_jfltexx.mk`).
- Вместо них AIDL: audio (`hal/audio`), bluetooth default, ClearKey, KeyMint и
  Gatekeeper (программные), light (Lineage), power и usb (AOSP example),
  vibrator (`hal/vibrator`), Wi-Fi (`wifi.mk`).
- Телефония на 7.2 пока выключена: наш rild объявляет radio AIDL версии 1, а
  FCM 202504 требует 3+. Нужен адаптер radio V3 и рабочий MDM9215.
- Нет пока: sensors, camera, gnss, nfc, thermal.

## 5. Структура каталогов

Каталоги создаём по мере работы, пустые заранее не заводим.

```
device/samsung/jf-common/mainline/
  ARCHITECTURE.md          этот документ
  README.md                сборка и известные проблемы (есть)
  BoardConfigMainline.mk   (есть)
  mainline.mk              (есть) + PRODUCT_PACKAGES новых HAL
  manifest.xml             базовый VINTF mainline: target-level 202504, без HIDL
  fstab.qcom, fstab.ramdisk, init.jf-mainline.rc   (есть)
  sepolicy/                (есть)
  ueventd.rc               автозагрузка модулей ядра по modalias (как udev)
  init.insmod.cfg          пустой список для init.insmod.sh (на 3.4 — свой)
  wifi.mk, init.jf-wifi.rc, jf-wifi-mac.sh   Wi-Fi на brcmfmac

  firmware/                прошивки, которых нет в vendor/samsung
    samsung/ice4.bin       битстрим ПЛИС ice4 (из исходников ядра 3.4)
    extract-ice4.py        как его получить заново

  config/                  данные, а не код
    audio/                 mixer_paths_tabla.xml (имена контролов mainline),
                           audio_policy_configuration.xml (формат 7.0, читает AIDL HAL)
    sensors/               список IIO-датчиков, ориентация, диапазоны
    power/                 powerhint.json
    thermal/               конфиг thermal HAL
    media/                 media_codecs.xml (c2.v4l2.*, c2.android.*)
    camera/                тюнинг libcamera

  hw/                      слой 2: без AIDL/binder, с тестами
    audio/                 libjfaudiohw: карта apq8064-tabla, PCM через tinyalsa,
                           маршруты через libaudioroute (динамик/трубка/наушники/микрофон)
    vibrator/              EV_FF: открыть устройство, загрузить эффект, play/stop
    modem/                 включение MDM9215, Sahara, транспорт QMI

  hal/                     слой 3: один каталог = один интерфейс
    vibrator/              IVibrator -> hw/vibrator          + vintf-фрагмент
    audio/                 android.hardware.audio.service-aidl.jf: IConfig + IModule
                           (AOSP default, свои потоки поверх hw/audio) + пустой
                           IFactory эффектов + vintf-фрагмент
    nfc/                   INfc -> ядро HAL Broadcom из jf-common/nfc
    gnss/                  IGnss -> loc_api из jf-common/gps
    radio/                 IRadio* -> hw/modem (если вариант А не сработает)
```

Подключение — из `mainline.mk` через `PRODUCT_PACKAGES`. Включение — только
VINTF-фрагментами, без правки общего `manifest.xml`, которым пользуется
сборка на 3.4.

## 6. Порядок работ

1. **Довести загрузку до `boot_completed`:** таймаут apexd (v11b), EINVAL
   в drm_hwcomposer, зависание после тёплой перезагрузки (лог через ramoops).
2. **Основа системы:** базовый `manifest.xml` для mainline, подсветка
   (Lineage, проверить), вибромотор (EV_FF), power (libperfmgr), thermal,
   USB-гаджет по штатной схеме, программные KeyMint/Gatekeeper, датчики
   (multihal + IIO).
3. **Связь:** Wi-Fi (загрузка brcmfmac, прошивка), Bluetooth.
4. **Звук:** проверить карту ASoC, затем маршрутизация и `mixer_paths`.
5. **Модем:** HSIC, загрузка MDM9215, QMI. Сначала проверить вариант А
   (старый qcril через мост), потом GPS и звук в звонке.
6. **Остальное:** камера (libcamera), аппаратное видео (v4l2_codec2), NFC,
   ИК.

## 7. Риски, которые слой совместимости не закрывает

1. **32 бита.** NetBpfLoad в Android 16 уже отказывается работать с
   32-битным ядром новее 6.7 и с 32-битным userspace на ядре 6.2+. Мы
   обходим это патчем `patches/mainline/packages_modules_Connectivity.patch`
   (см. `README.md`). Каждая такая проверка — патч фреймворка, который
   придётся переносить в каждую новую версию. Если Google совсем уберёт
   32-битную сборку, адаптеры не помогут.
2. **Графика без Vulkan.** У Adreno 320 есть только GLES 3.0 (freedreno);
   Vulkan для a3xx в Mesa нет. В Android 16 у RenderEngine ещё есть
   GL-бэкенд (`frameworks/native/libs/renderengine/skia/SkiaGLRenderEngine.cpp`),
   но рядом уже Vulkan-бэкенды Ganesh и Graphite. Если GL-путь уберут,
   понадобится свой патч.
3. **Безопасность.** TrustZone в mainline нет, поэтому KeyMint и Gatekeeper
   программные, и ключи не защищены аппаратно.
4. **Ресурсы.** 2 ГБ памяти; boot-раздел 10 МиБ, а zImage + DTB уже около
   8,2 МБ.
5. **Патчи фреймворка (`patches/`).** Их переносить дороже всего. Держим их
   как можно меньше и предпочитаем свойства и оверлеи.

## 8. Чек-лист при выходе новой версии Android

1. Сравнить `hardware/interfaces/compatibility_matrices` старой и новой
   версии: какие уровни FCM удалены, как сузились диапазоны версий AIDL.
2. Для каждого HAL из наших VINTF-фрагментов: входит ли наша версия в
   новый диапазон? Если нет — новый адаптер в `hal/`, слой 2 не трогаем.
3. Новые методы интерфейса, которым нужно железо, — реализовать в `hw/`.
4. Перенести патчи из `patches/`; проверить новые требования к ядру
   (eBPF, cgroups, NetBpfLoad).
5. Собрать и прогнать VTS для наших HAL (например,
   `atest VtsHalVibratorTargetTest`).

## 9. Ветка на ядре 3.4 и Android 17

Если ветку на 3.4 переносить на Android 17, уровень 5 придётся поднять
минимум до 7 (`compatibility_matrix.7.xml`). На уровне 7:

- **остаются допустимыми:** audio 6.0, audio.effect 6.0, bluetooth 1.1,
  camera.provider 2.4, keymaster 3.0, sensors 1.0, usb 1.0, composer 2.1,
  allocator 2.0, media.omx 1.0, renderscript 1.0, tetheroffload.config 1.0;
- **нужно заменить или убрать:** light 2.0, power 1.1, health 2.0,
  vibrator 1.0 (AIDL-версия уже есть), drm 1.0 (нужна 1.3+ или AIDL),
  gnss 1.0 (нужна 2.0+ или AIDL), nfc 1.0 (нужна 1.2 или AIDL), mapper 2.0
  (нужна 2.1+), soundtrigger 2.0, memtrack 1.0, configstore 1.1,
  contexthub 1.0, vr 1.0;
- **телефония** уже на AIDL — тут ничего делать не нужно.
