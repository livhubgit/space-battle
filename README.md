# space-battle

# комментарии к ДЗ 25 Микросервисная архитектура
## Сервис авторизации


## Как реализована авторизация

```mermaid
sequenceDiagram
    participant A as Агент (игрок)
    participant S as auth_service
    participant K as Kafka
    participant G as game_server

    Note over S,G: у обоих один секрет JWT_SECRET

    A->>S: 1. POST /auth/login (логин, пароль)
    S-->>A: пользовательский токен
    A->>S: 2. POST /battles (участники)
    S-->>A: battle_id = 1
    A->>S: 3. POST /battles/1/token
    alt участник боя
        S-->>A: игровой токен (game_id = 1)
    else не участник
        S-->>A: 403
    end
    A->>K: 4. приказ + token
    K->>G: 5. доставка сообщения
    G->>G: 6. проверка подписи, срока, game_id
    alt токен подходит
        G->>G: приказ в очередь игры
    else не подходит
        G->>G: Unauthorized, приказ отброшен
    end
```

Запросы 2 и 3 идут с заголовком `Authorization: Bearer <пользовательский токен>`.

`auth_service` это отдельный микросервис: выдаёт JWT. `game_server` проверяет их сам по общему
секрету и к сервису авторизации не обращается.

JWT это строка из трёх частей: заголовок, поля (claims) и подпись. Поля может прочитать кто угодно,
но изменить без секрета нельзя: подпись не сойдётся. HS256 это подпись одним общим секретом.

## Endpoints

| Запрос | Тело | Ответ |
|---|---|---|
| `POST /auth/login` | `{"login":"alice","password":"alice123"}` | 200 `{"token"}`, 400, 401 |
| `POST /battles` | `{"participants":["alice","bob"]}` | 201 `{"battle_id"}`, 400, 401 |
| `POST /battles/{id}/token` | пусто | 200 `{"token"}`, 401, 403 (не участник), 404 (нет боя) |

Запросы к `/battles` требуют заголовок `Authorization: Bearer <пользовательский токен>`.
Организатор боя берётся из этого токена. Демо-пользователи: `alice/alice123`, `bob/bob123`,
`carol/carol123`.

## Claims

| Claim | Значение |
|---|---|
| `iss` | `space-battle-auth` |
| `aud` | `auth-service` (пользовательский) или `game-server` (игровой) |
| `sub` | имя пользователя |
| `iat`, `exp` | время выдачи и окончания (срок 1 час) |
| `game_id` | только в игровом токене |

## Запуск

Секрет у обеих программ должен совпадать (для HS256 не короче 32 символов).

Терминал 1 запускаем auth_service:

```
cd build
JWT_SECRET=change-me-to-a-long-random-string-123 ./auth_service.exe
```

Терминал 2 запускаем game_server:

```
cd build
JWT_SECRET=change-me-to-a-long-random-string-123 KAFKA_BOOTSTRAP_SERVERS=<IP брокер>:9092 ./game_server.exe
```

Терминал 3

```
# 1. вход: скопировать token из ответа
curl -X POST http://127.0.0.1:8080/auth/login -d '{"login":"alice","password":"alice123"}'
USER_TOKEN=<token из ответа>

# 2. создать бой (первый получит id "1", он совпадает с демо-игрой на game_server)
curl -X POST http://127.0.0.1:8080/battles -H "Authorization: Bearer $USER_TOKEN" -d '{"participants":["alice","bob"]}'

# 3. получить игровой токен
curl -X POST http://127.0.0.1:8080/battles/1/token -H "Authorization: Bearer $USER_TOKEN"
```

В консольном producer (команды запуска для кафки ниже, в «Запуск демонстрации»):

```
1:{"game_id":"1","object_id":"548","operation_id":"Print","args":{"text":"hello"},"token":"<игровой токен>"}
```

`game_server` выводит `[game] game 1: {"text":"hello"}`. Без токена, с изменённым токеном
или с `"game_id":"2"` ничего напечатано не будет.

# комментарии к ДЗ 19 Системы обмена сообщениями

### Формат сообщения
 
JSON, одно сообщение на один приказ:
 
```json
{
  "game_id": "1",
  "object_id": "548",
  "operation_id": "Move",
  "args": { "velocity": 2 }
}
```
 
| Поле           | Для чего                                                        | Обязательное |
|----------------|-----------------------------------------------------------------|--------------|
| `game_id`      | в какую игру сообщение (маршрутизация)                          | да           |
| `object_id`    | какому игровому объекту приказ                                  | да           |
| `operation_id` | какую операцию выполнить (по нему в IoC ищется команда)         | да           |
| `args`         | параметры операции, вложенный JSON-объект                       | нет (по умолчанию `{}`) |
 
Сообщение разбирает `ParseMessage` (`src/message_endpoint/IncomingMessage.*`). Плохое сообщение
(не JSON, нет полей, поля не того типа) отвергается, на сервер это не влияет.
 
**Почему формат не зависит от конкретных правил игры (SOLID, принцип открытости/закрытости):**
 
- Endpoint не читает `args`. Что внутри, знает только команда. Новое правило игры значит новая
  операция в IoC и новые `args`, формат и endpoint не меняются.
- `operation_id` это только ключ поиска в IoC, а не имя функции. Из сообщения нельзя вызвать
  что-то, что не зарегистрировано как операция (префикс `Operations.` добавляет сервер).
- Неизвестные поля игнорируются: новые необязательные поля (например, `token` для авторизации
  или `message_id` для повторной доставки) можно добавлять, старые агенты и сервер не ломаются.
- Приказ, затрагивающий несколько объектов, передаётся через `args` (например, id цели). Несколько
  команд в одном сообщении это операция-макрос, список команд лежит в её `args`.
- Транспорт можно заменить: любой адаптер (Kafka, HTTP, MQTT) просто вызывает `handle(строка)`.

## Как сообщение проходит через сервер

- Kafka в CI не поднимается: тест с реальной Kafka пропускается, если не задана переменная
  `KAFKA_BOOTSTRAP_SERVERS`. Логика сервера проверяется тестами на строках JSON, без сети.
- `game_server` в ДЗ не требуется. Он добавлен для понимания механизмов и демонстрации всей цепочки целиком.

### В потоке Kafka

1. `KafkaConsumerAdapter::Run()` получает сообщение из `consume(100)`, достаёт из него строку
   (`payload`) и вызывает `m_endpoint.handle(payload)`.
2. `Endpoint::handle(payload)` делает три действия:
   - `ParseMessage` превращает строку JSON в `IncomingMessage` (`gameId`, `objectId`, `operationId`, `args`);
   - `GameRegistry::Find(gameId)` находит очередь нужной игры;
   - создаёт `InterpretCommand` и кладёт её в эту очередь: `queue->push(...)`.

После этого `handle` возвращает `Accepted`, и поток Kafka идёт читать следующее сообщение.
Игровой код он не выполняет.

### В потоке игры

Этот поток до сих пор спал в `pop()` на пустой очереди. `push` разбудил его (`notify_one`).

3. `ServerThread` достаёт из очереди `InterpretCommand` и вызывает её `execute()`.
4. `InterpretCommand::execute()`:
   - по `objectId` берёт из IoC объект (`"GameObject"`);
   - по `operationId` берёт из IoC команду (`"Operations." + operationId`, например `Operations.Print`),
     передавая ей объект и `args`;
   - вызывает `enqueue(cmd)`, и готовая команда встаёт в конец той же очереди игры.
5. `ServerThread` на следующем обороте цикла достаёт эту готовую команду и выполняет её.
   Для `Print` это строка `[game] game 1: {"text":"hello"}` в консоли.

Если на шагах 3-5 что-то бросит исключение (например, неизвестная операция), его ловит `try/catch`
в `ServerThread`, и поток игры продолжает работать со следующей командой.

### Итого

```
Поток Kafka:  consume -> handle -> разобрать, найти игру -> push(InterpretCommand)
                                                                  |  очередь игры
Поток игры:   pop(InterpretCommand) -> IoC: объект и операция -> push(команда)
              pop(команда) -> execute
```

### Запуск демонстрации

на виртуалке убунту
```
KAFKA_ADVERTISED_HOST=<IP адрес брокера> docker compose --profile ui up -d
```

`game_server` (консоль MSYS2 UCRT64), адрес брокера задаётся переменной окружения:

```
cd build
KAFKA_BOOTSTRAP_SERVERS=<адрес брокера>:9092 ./game_server.exe
```

Консольный producer на машине, где запущена Kafka:

```
docker exec -it kafka /opt/kafka/bin/kafka-console-producer.sh --bootstrap-server localhost:9092 \
  --topic game.commands --property parse.key=true --property key.separator=:
```

И отправить строки:

```
1:{"game_id":"1","object_id":"548","operation_id":"Print","args":{"text":"hello"}}
2:{"game_id":"2","object_id":"548","operation_id":"Print","args":{"text":"hello"}}
```

Всё до первого `:` это ключ сообщения Kafka. По ключу Kafka выбирает партицию топика, поэтому
в ключ кладём `game_id`: приказы одной игры идут в одну партицию и сохраняют порядок. Сервер ключ
не читает: игра определяется по полю `game_id` внутри JSON.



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