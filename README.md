<div align="center">

<img src="CatCards/menu_cat.png" width="72" alt="">

# CatCards

[![CI](https://github.com/Vitalka359/CatCards/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Vitalka359/CatCards/actions/workflows/ci.yml)

**Карточный тренажёр по стандартам C++ для Windows**

[**Скачать для Windows x64**](https://github.com/Vitalka359/CatCards/releases/latest/download/CatCards-Windows-x64.zip) · [Описание релиза](https://github.com/Vitalka359/CatCards/releases/latest)

C++17 · Win32 API · GDI+ · Direct2D · CMake · CTest

[Игровая логика](CatCards/game.h) · [Интерфейс](CatCards/CatCards.cpp) · [Тесты](tests/test.cpp) · [Сборка](#сборка)

</div>

![CatCards в действии — правильный и ошибочный ответы, смена тем и переход в личный кабинет](docs/demo.gif)

В каком стандарте появился `std::unique_ptr`, а в каком — `std::make_unique`? В [колоде](CatCards/deck.h) **100 карточек** с определениями и примерами кода — по 20 для C++98, C++11, C++14, C++17 и C++20.

Перетащите карточку на нужный стандарт или нажмите **1–5**. **Пробел** переворачивает карточку, **Enter** после ответа открывает следующую.

| Карточка с вопросом | Объяснение и пример кода |
| :---: | :---: |
| [![В каком стандарте появился std::apply?](docs/game.png)](docs/game.png) | [![Оборот карточки std::apply с верным ответом C++17](docs/answer.png)](docs/answer.png) |
| **Темы и масштаб** | **Личный кабинет** |
| [![Выбор темы и масштаба интерфейса](docs/settings.png)](docs/settings.png) | [![Прогресс и результаты по каждому стандарту](docs/profile.png)](docs/profile.png) |

## Как устроен раунд

![Пример карточки с вопросом о std::make_unique и ответом C++14](docs/card.svg)

Игра считает верные ответы с первой попытки. В конце раунда ошибочные карточки попадают в отдельную очередь. При повторной ошибке вопрос возвращается в её конец, а исходный результат сохраняется.

В [`Game`](CatCards/game.h) порядок показа и ответы хранятся отдельно от колоды. `std::shuffle` перемешивает индексы. При повторной ошибке `std::rotate` сдвигает только оставшуюся часть очереди.

```cpp
std::rotate(order.begin() + pos, order.begin() + pos + 1, order.begin() + end);
```

Сдвиг занимает **O(n)**, где *n* — число оставшихся вопросов. Для этой колоды перемещается максимум 100 индексов. Строки с определениями и примерами остаются на месте.

## Интерфейс и ресурсы

| Задача | Реализация |
| :--- | :--- |
| [Отрисовка и ввод](CatCards/CatCards.cpp) | GDI+ рисует кадр в буфер, затем `BitBlt` переносит его в окно. Для проверки кликов координаты мыши переводятся в ту же систему, что и при отрисовке. |
| [Масштаб и темы](CatCards/CatCards.cpp) | Окно обрабатывает `WM_DPICHANGED` при переходе между мониторами. Доступны системный масштаб, ручная настройка от 80 до 250% и шесть цветовых схем. |
| [Аватары](CatCards/avatar.h) | PNG сохраняет исходные цвета. [Direct2D](CatCards/profile_avatar_svg.h) при импорте SVG создаёт альфа-маску 256 × 256. При смене темы GDI+ перекрашивает её без повторного разбора SVG. |
| [Управление ресурсами](CatCards/profile_avatar_svg.h) | `ComPtr` управляет временем жизни COM-объектов, включая контекст Direct2D и документ SVG. Для растровых изображений используется `std::unique_ptr`. |

Профиль, настройки и незавершённый раунд хранятся локально в `HKEY_CURRENT_USER\Software\Vitalka359\CatCards`. При загрузке игра проверяет размер и версию сохранения, границы очереди и уникальность индексов.

## Сборка

**Visual Studio 2022** · Windows x64 · MSVC v143 · Windows SDK

Установите компонент «Разработка классических приложений на C++», откройте [`CatCards.sln`](CatCards.sln), выберите **Release | x64** и нажмите **Ctrl + F5**.

<details>
<summary><strong>Сборка через CMake 3.20+ и запуск тестов в PowerShell</strong></summary>

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\CatCards.exe
```

</details>

## Что проверяют тесты

[`DeckTests`](tests/test.cpp) проверяет **101 сценарий** с результатами от 0 до 100 верных ответов. Номер сценария задаёт начальное состояние `std::mt19937`.

- Названия уникальны, определения и примеры заполнены. На каждый стандарт приходится 20 карточек.
- Повторное нажатие не меняет уже принятый ответ.
- В разбор попадают только ошибки. Повторный промах оставляет карточку в очереди.
- После разбора всех ошибок результат первой попытки остаётся прежним.

Игровая логика не зависит от Win32. Её можно проверить отдельно на Linux с компилятором C++17.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target DeckTests
ctest --test-dir build --output-on-failure
```
