# WinRAlter

Небольшая Windows-утилита для быстрого запуска команд через графический интерфейс. Альтернатива Win+R

## Возможности

- запуск команд через Windows Shell с раскрытием переменных окружения, например `%APPDATA%` и `%USERPROFILE%\Downloads`;
- история ранее выполненных команд;
- автодополнение команд;
- удаление текущей команды из истории по Ctrl+Shift+Delete;

История сохраняется в `%LOCALAPPDATA%\WinRAlter\winralter.ini`. При первом чтении WinRAlter подхватывает существующую историю рядом с EXE или в директории «Документы».

![winralter.gif](winralter.gif)
## Сборка установщика Windows

Понадобятся Visual Studio 2022 с MSVC, MFC и Windows SDK, CMake 3.21+ и
[NSIS](https://nsis.sourceforge.io/Download). Если используется переносимый NSIS,
добавьте директорию с makensis.exe в PATH.

Выполните из директории проекта:

```powershell
cmake -S . -B build-cmake -G "Visual Studio 17 2022" -A x64
cmake --build build-cmake --config Release
cpack --config build-cmake/CPackConfig.cmake -C Release -B build-cmake/packages
```

Установщик WinRAlter-3.23.10.26-x64-Setup.exe появится в директории
build-cmake/packages. Для 32-разрядной сборки используйте -A Win32
и отдельную директорию сборки.
