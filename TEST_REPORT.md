# Aether Control 0.9.2 · Windows x64

[English manual](README.md) · [Руководство](README.ru.md) · [0.9.1 hardware tests / Аппаратные проверки](https://github.com/michael-systems/AetherControl/blob/v0.9.1/TEST_REPORT.md)

## English

- `.\build.ps1 -Tests` passed 490 offline checks, including the 480 existing checks. Additions cover the English default, both saved languages, the legacy CFG and preservation of malformed input.
- `.\build.ps1 -Signature` used simulated device data and intercepted browser, tray and window calls. The test exercised the regular startup code with an absent CFG and saved RU/EN preferences, with and without `--tray`. It checked the initial search, disconnected status, tray menu and both exact URLs. It clicked the language button, checked persistence and verified immediate link changes. Startup, hovering, right-click, cancelled gestures and dragging did not open a browser. The tests covered ShellExecute results 0, 2, 31, 32 and 33.
- Six views including the compact dashboard and expanded panel × two languages × 100%, 125%, 150% and 200% yielded 48 layouts. The renderer exercised normal, hover, offline and long-error states. The screenshots use simulated readings.
- The standalone and extracted portable EXEs were checked in separate writable directories. `--check-startup` calls the same configuration and launch-mode selection as normal startup and returns before the singleton, UI or HID work. Exit codes 10/11 indicate dashboard EN/RU. `--check-startup --tray` returns 20/21 for tray EN/RU. Each package covered missing, previous RU, previous EN, legacy, malformed and exclusively locked CFG files in both modes. The existing instance mutex was present. No CFG changed on startup.
- The unsigned EXE is 650,240 bytes. No physical device changes, browser navigation, real Explorer tray interaction, sleep or reboot tests were performed for this release. The LampArray workaround comes from measurements on 0.9.1.

## Русский

- `.\build.ps1 -Tests` прошёл 490 автономных проверок, включая все 480 прежних. Проверены английский по умолчанию, оба сохранённых языка, старый формат и защита повреждённого CFG.
- `.\build.ps1 -Signature` проверил обычный запуск и `--tray` без CFG и с настройками RU/EN, сообщения поиска и отсутствия мыши, меню трея и точные ссылки. Щелчок по кнопке языка менял адрес сразу и сохранял настройку. При запуске, наведении, правом щелчке, отмене и перетаскивании вызовов браузера не было. Проверены результаты ShellExecute 0, 2, 31, 32 и 33.
- Проверены 48 вариантов компоновки. Это шесть экранов в двух языках при 100%, 125%, 150% и 200%. Для каждого проверены обычный вид, наведение, отсутствие мыши и длинная ошибка. На снимках показаны тестовые данные.
- Отдельный EXE и EXE из ZIP проверены в разных каталогах. `--check-startup` и `--check-startup --tray` проверяют штатную загрузку параметров и выбор режима до обращения к уже запущенной программе, окнам и HID. Коды 10/11 обозначают щиток EN/RU, 20/21 обозначают трей EN/RU. В каждом комплекте пройдены оба режима без CFG, с прежними RU и EN, со старым форматом, с повреждённым и заблокированным файлом. Мьютекс работающего экземпляра присутствовал. Настройки при запуске не менялись.
- Размер EXE без цифровой подписи составляет 650 240 байт. Устройство, браузер и системный трей в проверках интерфейса заменены тестовыми объектами. Проверок на физической мыши, в реальном трее, после сна и перезагрузки для этой сборки не проводили. Наблюдения LampArray относятся к 0.9.1.
