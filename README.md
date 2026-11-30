# space-battle

# комментарии к ДЗ 13 Адаптер и мост 

- Генератор сделан  на Python с `cxxheaderparser`: это парсер C++ (namespace, ссылки, шаблоны), а не регулярки, и при этом ставится одной командой `pip`, в отличие от libclang. Интерфейсы остаются обычными C++-классами, как в условии.
В ходе анализа способов решил такой метод использовать для данного ДЗ

`MovableAdapterManual` и `RotableAdapterManual` были написаны вручную, чтобы разобраться до появления генератора. Они нигде не используются, но оставлены в проекте.

# генерация адаптеров

`scripts/generate_adapters.py` читает заголовки интерфейсов (абстрактные классы) и генерирует
адаптеры, которые пробрасывают вызовы в IoC. Запускается в CMake перед компиляцией,
результат в: `build/generated/adapters`.

## Правила ключей IoC

| Метод             | Ключ              | Адаптер делает                    |
|-------------------|-------------------|-----------------------------------|
| `T getXxx()`      | `Class.xxx.get`   | `return Resolve<T>(key, {obj})`   |
| `void setXxx(T)`  | `Class.xxx.set`   | `Resolve<CommandPtr>(key, {obj, v})->execute()` |
| `void finish()`   | `Class.finish`    | `Resolve<CommandPtr>(key, {obj})->execute()` |
| `R other(args)`   | `Class.other`     | `return Resolve<R>(key, {obj, args...})` |

Создание адаптера: `Ioc::Resolve<std::shared_ptr<Movable>>("Adapter", Args{std::type_index(typeid(Movable)), obj})`
(стратегия в `src/adapters/RegisterAdapters.cpp`).

## Пункт 3 ДЗ (нестандартные методы)

Поведение определяет возвращаемый тип: `void` это команда (IoC возвращает её, адаптер выполняет),
метод с результатом это запрос (адаптер возвращает значение). Пример: `Finishable::finish()`.

Для проверки добавлен тестовый интерфейс `src/Finishable.h` с одним методом
`virtual void finish() = 0;`. Для него генерируется `FinishableAdapter`, а ключ IoC
получается `Finishable.finish` (без `.get`/`.set`). Тесты:
`AdapterBridgeTest.VoidMethodWithoutArgsBecomesCommand` (адаптер выполняет команду из IoC)
и `AdapterGenerator.VoidMethodBecomesCommandWithPlainKey` (проверка ключа в сгенерированном коде).

## Нюансы

- Имя интерфейса = имя файла = имя класса. Префикс `I` из имени адаптера убирается.
- Генерируются только чисто виртуальные методы; возврат по ссылке запрещён.
- Новый интерфейс: имя в `ADAPTER_INTERFACES` (CMake) + include и `entry<>` в `RegisterAdapters.cpp`.
- Очистка сгенерированного: `cmake --build build --target clean_generated`.

## Сборка

Нужен Python с `cxxheaderparser` ; CMake берёт `.venv` из корня, иначе системный Python.

```
python -m venv .venv && .venv/bin/python -m pip install cxxheaderparser
cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

для Windows: .venv\Scripts\python.exe