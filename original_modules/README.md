# original_modules — оригинальные исходники Bruce (справочно)

**English below.**

Здесь лежат **все** оригинальные `.cpp`/`.c` файлы модулей и ядра Bruce, которые этот порт
**не компилирует** (232 файла, ~3,5 МБ): `core/` и `modules/` из апстрима.

Зачем они здесь:

- это архив, чтобы при желании вернуть любую функцию и посмотреть, как она была написана;
- папка находится **вне** `src/`, поэтому Arduino IDE / arduino-cli её не собирает и прошивка
  не меняется.

Почему они не собраны в этой прошивке:

- на плате нет соответствующего железа (RFID/PN532, CC1101/Sub-GHz, NRF24, GPS, микрофон,
  SD-карта, Ethernet, USB OTG, ИК-приёмник);
- в проекте нет нужных библиотек (MFRC522, CC1101, TinyGPS и т.п.);
- бюджет флеша и IRAM уже почти исчерпан: 3 044 160 из 3 145 728 Б прошивки и 125 311 из
  131 072 Б IRAM. Эти модули добавили бы несколько мегабайт кода и не влезли бы физически.

Вернуть файл в сборку можно так: скопировать его в `src/` на то же место, добавить недостающую
библиотеку и снять guard `BRUCE_INOLIB_BOARD`, если он есть. Без соответствующего железа функция
всё равно работать не будет.

---

All upstream Bruce `core/` and `modules/` sources that this port does **not** compile
(232 files, ~3.5 MB) are archived here for reference. This directory is outside `src/`, so the
Arduino build ignores it. These modules need hardware (RFID, CC1101, NRF24, GPS, mic, SD,
Ethernet, USB OTG, IR receiver) and libraries that this board/project does not have, and the
3 MB application slot plus IRAM are already almost full — they cannot be enabled as-is.
