# ChordLab

Генератор аккордовых последовательностей для Logic Pro. Работает как MIDI FX на инструментальной дорожке и воспроизводит аккорды через выбранный инструмент.

[Скачать ChordLab 1.0.1](https://github.com/Abynarc/ChordLab/releases/tag/v1.0.1)

![Интерфейс ChordLab 1.0.1](ChordLab.png)

## Установка

1. Закрой Logic Pro. Если у тебя есть ручная копия `ChordLab.component` в `~/Library/Audio/Plug-Ins/Components/`, перемести её в резервную папку перед установкой через PKG.
2. Открой DMG из релиза и запусти `ChordLab.pkg`. Установщик помещает компонент в `/Library/Audio/Plug-Ins/Components/`. Если предпочитаешь ручную установку или уже пользуешься пользовательской копией, скачай ZIP и скопируй компонент в пользовательскую папку Components.
3. В Logic Pro добавь ChordLab в слот **MIDI FX** инструментальной дорожки.

Сборка предназначена для Mac с Apple Silicon. Целевая версия macOS — 11.0 и новее. Тестовая сборка без Developer ID и нотариального заверения Apple.

## Первый паттерн

1. Выбери тональность, гамму и длину, затем нажми **Generate**.
2. Включи **Preview** и запусти воспроизведение в Logic. Нажми на аккорд в ленте, если хочешь его заменить.
3. Перетащи паттерн на дорожку кнопкой **Drag MIDI to Logic** или сохрани MIDI через **Save MIDI**.
4. Выключи **Preview**, чтобы услышать перенесённый регион.

В 1.0.1 новые экземпляры начинают с Velocity 120. Ползунок сразу меняет текущий паттерн.

## Сборка из исходников

Понадобятся macOS, Xcode с инструментами командной строки и CMake 3.22 или новее.

```sh
git clone --recurse-submodules https://github.com/Abynarc/ChordLab.git
cd ChordLab
cmake --preset arm64-release
cmake --build --preset arm64-release
```

Готовый компонент находится в `build/arm64-release/ChordLab_artefacts/Release/AU/ChordLab.component`. JUCE 8.0.12 подключается как подмодуль на закреплённом коммите.
