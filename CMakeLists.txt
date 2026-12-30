cmake_minimum_required(VERSION 3.14)
project(SpaceBattle)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------- Google Test ----------
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
FetchContent_MakeAvailable(googletest)

# ---------- JSON ----------
FetchContent_Declare(
    json 
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    )
FetchContent_MakeAvailable(json)

# ---------- JWT (нужен установленный OpenSSL) ----------
set(JWT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    jwt-cpp
    URL https://github.com/Thalhammer/jwt-cpp/archive/refs/tags/v0.7.1.zip
)
FetchContent_MakeAvailable(jwt-cpp)

# ---------- HTTP-сервер (только для auth_service) ----------
# cpp-httplib это один заголовочный файл, поэтому скачиваем только его
# (архив проекта может не распаковаться на Windows из-за имён файлов внутри).
set(HTTPLIB_DIR "${CMAKE_BINARY_DIR}/httplib")
if(NOT EXISTS "${HTTPLIB_DIR}/httplib.h")
    file(DOWNLOAD
        https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.18.7/httplib.h
        "${HTTPLIB_DIR}/httplib.h"
        STATUS _httplib_status)
    list(GET _httplib_status 0 _httplib_code)
    if(NOT _httplib_code EQUAL 0)
        file(REMOVE "${HTTPLIB_DIR}/httplib.h")
        message(FATAL_ERROR "Cannot download httplib.h: ${_httplib_status}")
    endif()
endif()

# ---------- Генерация адаптеров ----------

# 1. Выбираем Python для генератора: сначала venv проекта, иначе системный.
set(_VENV_PYTHON "")
if(WIN32)
    if(EXISTS "${CMAKE_SOURCE_DIR}/.venv/Scripts/python.exe")
        set(_VENV_PYTHON "${CMAKE_SOURCE_DIR}/.venv/Scripts/python.exe")
    elseif(EXISTS "${CMAKE_SOURCE_DIR}/.venv/bin/python.exe")
        set(_VENV_PYTHON "${CMAKE_SOURCE_DIR}/.venv/bin/python.exe")
        endif()
else()
    set(_VENV_PYTHON "${CMAKE_SOURCE_DIR}/.venv/bin/python")    
endif()

if(EXISTS "${_VENV_PYTHON}")
    set(ADAPTER_PYTHON "${_VENV_PYTHON}")
else()
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    set(ADAPTER_PYTHON "${Python3_EXECUTABLE}")
endif()

# 2. Проверяем, что установлен cxxheaderparser. Если нет, останавливаемся сразу
#    при конфигурации, а не посреди сборки с непонятной ошибкой.
execute_process(
    COMMAND "${ADAPTER_PYTHON}" -c "import cxxheaderparser"
    RESULT_VARIABLE _cxx_ok
    OUTPUT_QUIET ERROR_QUIET)
if(NOT _cxx_ok EQUAL 0)
    message(FATAL_ERROR
        "cxxheaderparser is not installed for ${ADAPTER_PYTHON}\n"
        "Fix: python -m venv .venv && .venv/bin/python -m pip install cxxheaderparser\n"
        "     (on Windows: .venv\\Scripts\\python.exe -m pip install cxxheaderparser)")
endif()

# 3. Список интерфейсов, для которых генерируются адаптеры.
#    Имя = имя файла src/<Имя>.h = имя класса (без префикса 'I').
#    После добавления имени дополнить и RegisterAdapters.cpp (include + entry).
set(ADAPTER_INTERFACES
    Movable
    Rotable
    FuelConsumable
    VelocityChangeable
    Finishable
)

# 4. Из списка вычисляем три списка путей:
#    - исходные заголовки интерфейсов (вход генератора);
#    - сгенерированные .cpp и .h (выход генератора).
#    Сгенерированные файлы лежат в папке сборки, а не в исходниках.
set(GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(ADAPTER_HEADERS   "")
set(GENERATED_SOURCES "")
set(GENERATED_HEADERS "")
foreach(name IN LISTS ADAPTER_INTERFACES)
    list(APPEND ADAPTER_HEADERS   "${CMAKE_CURRENT_SOURCE_DIR}/src/${name}.h")
    list(APPEND GENERATED_SOURCES "${GENERATED_DIR}/adapters/${name}Adapter.cpp")
    list(APPEND GENERATED_HEADERS "${GENERATED_DIR}/adapters/${name}Adapter.h")
endforeach()

# 5. Правило генерации: «чтобы получить OUTPUT, выполни COMMAND».
#    - OUTPUT перечисляет и .cpp, и .h: так сборочная система знает, что оба
#      создаёт генератор, и запускает его до компиляции (важно для Ninja).
#    - DEPENDS: если изменился интерфейс или сам скрипт, генерация повторится.
#    - VERBATIM: корректное экранирование путей с пробелами.
add_custom_command(
    OUTPUT ${GENERATED_SOURCES} ${GENERATED_HEADERS}
    COMMAND ${CMAKE_COMMAND} -E make_directory "${GENERATED_DIR}/adapters"
    COMMAND "${ADAPTER_PYTHON}"
            "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_adapters.py"
            "${GENERATED_DIR}/adapters"
            ${ADAPTER_HEADERS}
    DEPENDS ${ADAPTER_HEADERS}
            "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_adapters.py"
    COMMENT "Generating adapter classes from interfaces"
    VERBATIM
)

# 6. Явная команда «clear» из задания: удаляет сгенерированные файлы.
#    Запуск: cmake --build . --target clean_generated
#    (обычный target clean тоже их удаляет, это просто отдельная кнопка)
add_custom_target(clean_generated
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${GENERATED_DIR}"
    COMMENT "Removing generated adapter files")
# ---------------------------------------

# ---------- Библиотека авторизации ----------
# Отдельно от space_battle: auth_service не зависит от кода игры и Kafka.
add_library(
  auth_core
  src/auth/JwtService.cpp
  src/auth/BattleStore.cpp
  src/auth/AuthService.cpp
)
target_include_directories(auth_core PUBLIC src)
target_link_libraries(auth_core PRIVATE jwt-cpp::jwt-cpp)


# ---------- Библиотека проекта ----------
# Сюда входят обычные исходники и сгенерированные адаптеры.
# Генерированные файлы указаны как исходники, поэтому генерация запускается
# автоматически перед сборкой библиотеки.
add_library(
  space_battle
  src/Move.cpp
  src/Rotate.cpp
  src/CommandProcessor.cpp
  src/ExceptionHandlerStore.cpp
  src/commands/ExceptionToLogCommand.cpp
  src/commands/PutInQueueCommand.cpp
  src/commands/RepeatCommand.cpp
  src/commands/RepeatTwiceCommand.cpp
  src/ExceptionHandlers.cpp
  src/commands/CheckFuelCommand.cpp
  src/commands/BurnFuelCommand.cpp
  src/commands/MacroCommand.cpp
  src/commands/LineMoveCommand.cpp
  src/commands/ChangeVelocityCommand.cpp
  src/commands/RotateWithVelocityCommand.cpp
  src/Ioc/Ioc.cpp
  src/Ioc/UpdateIocResolveDependencyStrategyCommand.cpp
  src/scope/InitCommand.cpp
  src/scope/SetCurrentScopeCommand.cpp
  src/scope/ClearCurrentScopeCommand.cpp
  src/scope/RegisterDependencyCommand.cpp
  src/scope/DependencyResolver.cpp
  src/scope/NewScopeCommand.cpp
  src/scope/SetCurrentScopeByIdCommand.cpp
  src/adapters/RegisterAdapters.cpp   # ручная таблица адаптеров
  ${GENERATED_SOURCES}                # сгенерированные .cpp
  ${GENERATED_HEADERS}                # сгенерированные .h
  src/threads/BlockingQueue.cpp
  src/threads/ServerThread.cpp
  src/commands/StartCommand.cpp
  src/commands/HardStopCommand.cpp
  src/commands/SoftStopCommand.cpp
  src/message_endpoint/IncomingMessage.cpp
  src/message_endpoint/GameRegistry.cpp
  src/message_endpoint/Endpoint.cpp
  src/message_endpoint/InterpretCommand.cpp
  src/message_endpoint/KafkaConsumerAdapter.cpp
)
# PUBLIC: пути include нужны и самой библиотеке, и тем, кто её линкует (тестам).
#  - ${GENERATED_DIR} позволяет писать #include "adapters/MovableAdapter.h"
#  - src позволяет писать #include "Movable.h", "Ioc/Ioc.h" и т.д.
target_include_directories(space_battle PUBLIC ${GENERATED_DIR} src)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(RDKAFKA_CPP REQUIRED IMPORTED_TARGET rdkafka++)

target_link_libraries(space_battle PUBLIC
    PkgConfig::RDKAFKA_CPP
    nlohmann_json::nlohmann_json
    Threads::Threads
    auth_core)



# ---------- Тесты ----------
enable_testing()
add_executable(
  space_battle_tests
  tests/test_move_rotate.cpp
  tests/test_cmd_exception_to_log.cpp
  tests/test_macrocommand.cpp
  tests/test_ioc.cpp
  tests/test_adapter_bridge.cpp       # адаптеры + стратегия "Adapter" через IoC
  tests/test_adapter_generator.cpp    # запускает сам скрипт-генератор
  tests/test_actor_threads.cpp
  tests/test_messages_endpoint.cpp
  tests/test_auth.cpp
)

# Передаём в тесты пути как макросы препроцессора. Тест генератора запускает
# python со скриптом и читает заголовки интерфейсов из src.
target_compile_definitions(space_battle_tests PRIVATE
  ADAPTER_GEN_PYTHON="${ADAPTER_PYTHON}"
  ADAPTER_GEN_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_adapters.py"
  ADAPTER_GEN_HEADERS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src"
  ADAPTER_GEN_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
)

add_executable(game_server src/game_server.cpp)
target_link_libraries(game_server PRIVATE space_battle)

add_executable(auth_service src/auth_service.cpp src/auth/HttpAuthServer.cpp)
target_link_libraries(auth_service PRIVATE
  auth_core nlohmann_json::nlohmann_json Threads::Threads)
target_include_directories(auth_service SYSTEM PRIVATE "${HTTPLIB_DIR}")
if(WIN32)
  # cpp-httplib требует API Windows 10
  target_compile_definitions(auth_service PRIVATE _WIN32_WINNT=0x0A00)
  target_link_libraries(auth_service PRIVATE ws2_32)
endif()

target_link_libraries(space_battle_tests space_battle GTest::gmock_main Threads::Threads)

include(GoogleTest)
gtest_discover_tests(space_battle_tests)