# Происхождение кода и протокольных сведений

Проверка 13 декабря 2026 года. Все пять репозиториев открывались, GitHub возвращал для них archived = false. Ни один из них не нужен при сборке или запуске. Ни их тексты программ, ни готовые исполняемые модули, графика и шрифты не включены. Реализация на C++ написана для этого проекта. Форматы сообщений сверялись с открытыми описаниями, наблюдениями разных реализаций и ответами физической мыши.

| Проект | Лицензия и платформа | Применимость и ограничения |
|---|---|---|
| [LogiTray](https://github.com/infinitysky/LogitechGDeviceInfo) | MIT, Rust, Win32 | Авторы проверяли G502 X PLUS LIGHTSPEED. Полезен разбор [владения RGB и параметров эффектов](https://github.com/infinitysky/LogitechGDeviceInfo/blob/main/src/features/rgb.rs). У 8071 нет такого чтения эффекта, как у 8070. Сверены признаки конфликта программ. |
| [G502 X Control](https://github.com/efaraz27/g502x-control) | GPL-2.0-or-later, Rust | Специализирован под эту мышь. Есть нативный Windows-бэкенд, но [испытания авторов на железе](https://github.com/efaraz27/g502x-control/blob/main/VALIDATION.md) относятся к Linux. Сильная сторона — проверка секторов и сохранение неизвестных байтов. Риск обрыва при записи остаётся. |
| [libratbag](https://github.com/libratbag/libratbag) | MIT, Linux, ratbagd / D-Bus | [Карточка модели](https://github.com/libratbag/libratbag/blob/master/data/devices/logitech-g502-x-plus.device) учитывает второй слот LED и нумерацию с единицы. [Описание в реализации HID++](https://github.com/libratbag/libratbag/blob/master/src/hidpp20.c) помогло сверить команды, разметку и CRC. Для штатного Win32 не требуется демон Linux. |
| [Solaar](https://github.com/pwr-Solaar/Solaar) | GPL-2.0, Linux | Большой охват LIGHTSPEED и профилей. [Формат записей](https://github.com/pwr-Solaar/Solaar/blob/master/lib/logitech_receiver/hidpp20.py) сверялся по смыслу полей. Поддержка отдельных функций не удостоверяет каждую операцию на этой ревизии мыши. |
| [HIDAPI](https://github.com/libusb/hidapi) | [На выбор](https://github.com/libusb/hidapi/blob/master/LICENSE.txt) BSD-3-Clause, GPL-3.0 или HIDAPI original. Windows и другие ОС | Надёжная переносимая основа для обмена HID, готовой логики G502 нет. Изучен [Windows-бэкенд](https://github.com/libusb/hidapi/blob/master/windows/hid.c). Для одной платформы достаточно системного HID API. |

[Справочник Logitech HID++ 2.0](https://github.com/Logitech/cpg-docs/blob/master/hidpp20/README.rst) задаёт кадр, адресацию и поиск функций через IRoot. [Описание G502 X PLUS](https://www.logitechg.com/en-us/shop/p/g502-x-plus-wireless-lightforce.910-006169) относится к физическим возможностям изделия. Количество диодов и количество управляемых групп для конкретной команды различаются.

## Что входит в поставку

- Исходный код, знак и процедурная графика Aether Control лицензированы на условиях MIT. Файл ICO воспроизводится из assets/icon.cpp и src/art.hpp.
- MSVC, Windows SDK и системные DLL предоставляются Microsoft по их условиям. Сборка использует статическую библиотеку времени выполнения MSVC (/MT) и штатные API Windows. Инструменты Microsoft и отдельные DLL не распространяются с проектом.
- Georgia и Segoe UI выбираются из установленных в Windows шрифтов. Файлы шрифтов не распространяются.
- Logitech, G HUB, LIGHTSYNC и LIGHTSPEED упомянуты для описания совместимости. Aether Control — независимое приложение.
- Образы памяти принадлежат владельцу устройства. Не включайте их в публичный репозиторий.

## Дополнительная проверка для 0.9.1 от 14 декабря 2026 года

- В [документации OpenGHub по освещению](https://github.com/Slyvan25/OpenGHub/blob/master/docs/lighting.md) приведены параметры именно G502 X PLUS. [Разбор 8071 в logirgb](https://github.com/mevdschee/logirgb/blob/main/research/8071-rgb-effects.md) помог различить флаги временного и постоянного хранения.
- В [коде g502x-control](https://github.com/efaraz27/g502x-control/blob/main/src/device.rs) раздельно рассмотрены set_rgb, set_leds и set_rate. Границы проверки авторов приведены в их [VALIDATION.md](https://github.com/efaraz27/g502x-control/blob/main/VALIDATION.md).
- Для выбора между 8060 и 8100 проверены [драйвер libratbag](https://github.com/libratbag/libratbag/blob/master/src/driver-hidpp20.c), [реализация обмена](https://github.com/libratbag/libratbag/blob/master/src/hidpp20.c) и [опыт Hidra](https://github.com/Husseinadq/hidra).
- Метод измерения основан на [Raw Input в Windows](https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input). Влияние фонового окна на частоту рассмотрено в [отдельном исследовании](https://wiki.boosterx.org/en/windows-research/input/background-raw-input-throttling/). Решение исключить фоновые отсчёты принято по результатам двух разных измерений на проверенной машине.

Дополнительные материалы использованы для сравнения поведения устройств. Код, библиотеки и исполняемые файлы этих проектов в поставку не входят.
