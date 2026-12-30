// auth_service: микросервис авторизации (отдельная программа с HTTP API).
//
// Переменные окружения:
//   JWT_SECRET - общий секрет с игровым сервером (обязательна)
//   AUTH_HOST  - адрес, на котором слушать (по умолчанию 127.0.0.1)
//   AUTH_PORT  - порт (по умолчанию 8080)
// Остановка: Ctrl+C
//
// Здесь только СБОРКА деталей, как в game_server.cpp.

#include <cstdlib>
#include <iostream>
#include <string>

#include "auth/AuthService.h"
#include "auth/HttpAuthServer.h"

int main()
{
    const char *secret = std::getenv("JWT_SECRET");
    if (!secret || !*secret)
    {
        std::cerr << "Set the JWT_SECRET environment variable\n";
        return 1;
    }
    const char *hostEnv = std::getenv("AUTH_HOST");
    const char *portEnv = std::getenv("AUTH_PORT");
    const std::string host = hostEnv ? hostEnv : "127.0.0.1";
    const int port = portEnv ? std::atoi(portEnv) : 8080;

    JwtService jwt(secret);
    BattleStore battles;
    AuthService auth(jwt, battles);

    httplib::Server server;
    RegisterAuthRoutes(server, auth);

    std::cout << "Auth service: http://" << host << ":" << port << std::endl;
    if (!server.listen(host, port)) // блокируется, пока сервер работает
    {
        std::cerr << "Cannot listen on " << host << ":" << port << "\n";
        return 1;
    }
    return 0;
}
