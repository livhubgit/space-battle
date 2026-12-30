#include "auth/HttpAuthServer.h"

#include <optional>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

namespace
{
    // записывает в ответ код и JSON
    void Reply(httplib::Response &res, int status, const nlohmann::json &body)
    {
        res.status = status;
        res.set_content(body.dump(), "application/json");
    }

    // Пользователь из заголовка "Authorization: Bearer <токен>"
    std::optional<std::string> CurrentUser(const httplib::Request &req, const AuthService &auth)
    {
        const std::string header = req.get_header_value("Authorization");
        const std::string prefix = "Bearer ";
        if (header.rfind(prefix, 0) != 0) // заголовок не начинается с "Bearer "
            return std::nullopt;
        return auth.Authenticate(header.substr(prefix.size()));
    }
}

void RegisterAuthRoutes(httplib::Server &server, AuthService &auth)
{
    // Вход: {"login":"alice","password":"alice123"} -> {"token":"..."}
    server.Post("/auth/login", [&auth](const httplib::Request &req, httplib::Response &res)
                {
        auto body = nlohmann::json::parse(req.body, nullptr, false); // false: без исключений
        if (!body.is_object() || !body.contains("login") || !body["login"].is_string() ||
            !body.contains("password") || !body["password"].is_string())
            return Reply(res, 400, {{"error", "login and password are required"}});

        auto token = auth.Login(body["login"].get<std::string>(),
                                body["password"].get<std::string>());
        if (!token)
            return Reply(res, 401, {{"error", "wrong login or password"}});
        Reply(res, 200, {{"token", *token}}); });

    // Новый бой: {"participants":["alice","bob"]} -> {"battle_id":"1"}
    server.Post("/battles", [&auth](const httplib::Request &req, httplib::Response &res)
                {
        // Организатора берём из токена, а не из тела: иначе можно назваться кем угодно
        auto user = CurrentUser(req, auth);
        if (!user)
            return Reply(res, 401, {{"error", "unauthorized"}});

        auto body = nlohmann::json::parse(req.body, nullptr, false);
        if (!body.is_object() || !body.contains("participants") ||
            !body["participants"].is_array() || body["participants"].empty())
            return Reply(res, 400, {{"error", "participants must be a non-empty array"}});

        std::set<std::string> participants;
        for (const auto &p : body["participants"])
        {
            if (!p.is_string() || p.get<std::string>().empty())
                return Reply(res, 400, {{"error", "participant must be a non-empty string"}});
            participants.insert(p.get<std::string>());
        }
        Reply(res, 201, {{"battle_id", auth.CreateBattle(*user, participants)}}); });

    // Игровой токен: POST /battles/1/token -> {"token":"..."}
    //: здесь может быть любое значение, запомни его под именем id
    server.Post("/battles/:id/token", [&auth](const httplib::Request &req, httplib::Response &res)
                {
        auto user = CurrentUser(req, auth);
        if (!user)
            return Reply(res, 401, {{"error", "unauthorized"}});
        const auto result = auth.IssueGameToken(*user, req.path_params.at("id"));
        if (result.status == GameTokenStatus::BattleNotFound)
            return Reply(res, 404, {{"error", "battle not found"}});
        if (result.status == GameTokenStatus::NotParticipant)
            return Reply(res, 403, {{"error", "you are not a participant"}});
        Reply(res, 200, {{"token", result.token}}); });
}
