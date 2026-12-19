# Aether Control 0.9.2 · Pre-release

## English

[Michael Systems](https://mickpro.net/en/) · Windows 11 x64 · G502 X PLUS over LIGHTSPEED

- A fresh installation starts in English, including the tray menu. To switch to Russian, open **Control panel › → Settings → Language** and click **English**. Existing English and Russian preferences take priority.
- Hover over the brass Michael Systems mark to see its destination. Left-click to open the site in the current interface language. No background requests.
- Exit Aether from the tray and replace the EXE. Keep `AetherControl.cfg` beside it. The portable ZIP includes documentation and no personal configuration.

**LIGHTSYNC greyed out?** Logitech LampArray Service can interfere on some systems. Close other RGB tools, power-cycle the mouse and check again. See the [workaround](https://mickpro.net/en/lab/lamparray/). This was observed on 0.9.1. Version 0.9.2 was tested offline and does not change device control.

[English manual](https://github.com/michael-systems/AetherControl/blob/v0.9.2/README.md) · Unsigned EXE, 650,240 bytes. Verify both downloads with `SHA256SUMS.txt`.

## Русский

[Michael Systems](https://mickpro.net/ru/) · Windows 11 x64 · G502 X PLUS через LIGHTSPEED

- При первом запуске интерфейс и меню трея открываются на английском. Откройте **Control panel › → Settings → Language** и нажмите **English**. При обновлении сохраняется выбранный ранее язык.
- Наведите указатель на латунную подпись Michael Systems, чтобы увидеть адрес. Щелчок левой кнопкой откроет сайт на языке программы. Фоновых запросов нет.
- Выйдите из Aether через трей и замените EXE. Оставьте рядом `AetherControl.cfg`. В ZIP есть документация, личных настроек нет.

**LIGHTSYNC недоступен?** На некоторых системах управлению мешает Logitech LampArray Service. Закройте другие RGB-программы, выключите и снова включите мышь. См. [разбор и обходной путь](https://mickpro.net/ru/lab/lamparray/). Наблюдение относится к 0.9.1. Версия 0.9.2 прошла автономные проверки, управление устройством не менялось.

[Руководство на русском](https://github.com/michael-systems/AetherControl/blob/v0.9.2/README.ru.md) · EXE без цифровой подписи, 650 240 байт. Суммы обоих файлов приведены в `SHA256SUMS.txt`.

# Aether Control 0.9.1 · 14 декабря 2026

## Исправления

- **LIGHTSYNC.** Временные эффекты направляются в RAM контроллера. Проверены гашение, постоянный цвет, яркость, дыхание, цикл и возврат исходного эффекта. Программа сохраняет выключение отдельно от подготовленного цвета. Владелец проверил перезапуск EXE.
- **Частота.** Разделены выбранное значение и ответ мыши. В режиме встроенной памяти используются профили. Значение проверяется повторным чтением. При совпадении частоты целевого профиля нет записи во flash. Смена сохранённого периода требует подтверждения, свежей копии и проверки нового содержимого.
- **Ошибки.** Добавлены код HID++, причина отказа и локальный журнал. Устранено прерывание команды при первом пропущенном ответе на чтение заряда. При тайм-ауте одиночный повтор разрешён для определённых запросов чтения. Передача сектора не повторяется.
- **Совместимость.** Сохранены панель, управление из трея, языки интерфейса и переносимый EXE. Aether-2 читает старые параметры Aether-1. Для отката сохранён EXE 0.9.0 и исходный архив.

## Перед использованием

Включённый профиль определяет действия кнопок и базовый DPI. Перед переходом проверьте номер профиля и различия кнопок в диалоге. Имеет смысл один раз подготовить нужные частоты и дальше выбирать готовые профили. Переход между уже настроенными профилями не расходует ресурс перезаписи сектора.

Программа не меняет прошивку, драйверы и режим встроенной памяти. Результаты последующих проверок после сна и выключения приведены в руководстве. [Подробная инструкция](README.ru.md) · [Результаты испытаний](TEST_REPORT.md)
