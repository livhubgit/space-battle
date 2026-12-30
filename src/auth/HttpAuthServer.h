#pragma once

#include <httplib.h>

#include "auth/AuthService.h"

// Тонкий HTTP-адаптер: переводит HTTP-запросы в вызовы AuthService.
void RegisterAuthRoutes(httplib::Server &server, AuthService &auth);
