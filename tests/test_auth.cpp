// Тесты авторизации: без сети, портов, Kafka и sleep.
#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <string>

#include <nlohmann/json.hpp>

#include "auth/AuthService.h"
#include "message_endpoint/Endpoint.h"
#include "message_endpoint/GameRegistry.h"
#include "threads/BlockingQueue.h"

namespace
{
    const std::string Secret = "test-secret-only-for-unit-tests-0123456789";

    // Имя фикстуры уникальное во всём тестовом бинарнике
    class JwtAuthTest : public ::testing::Test
    {
    protected:
        JwtService jwt{Secret};
        BattleStore battles;
        AuthService auth{jwt, battles};
    };

    std::string MessageWithToken(const std::string &token)
    {
        nlohmann::json j = {{"game_id", "1"}, {"object_id", "548"}, {"operation_id", "Print"}};
        if (!token.empty())
            j["token"] = token;
        return j.dump();
    }
}

// Два новых боя получают разные id.
TEST_F(JwtAuthTest, BattlesGetDifferentIds)
{
    EXPECT_NE(auth.CreateBattle("alice", {"alice"}), auth.CreateBattle("alice", {"alice"}));
}

// Участник (bob) получает игровой токен, и тот проходит проверку для этого боя.
// Посторонний (carol) получает NotParticipant,
// а запрос на несуществующий бой "999" даёт BattleNotFound.
TEST_F(JwtAuthTest, OnlyParticipantGetsGameToken)
{
    const auto id = auth.CreateBattle("alice", {"alice", "bob"});

    const auto bob = auth.IssueGameToken("bob", id);
    ASSERT_EQ(bob.status, GameTokenStatus::Ok);
    EXPECT_TRUE(jwt.Verify(bob.token, id));

    EXPECT_EQ(auth.IssueGameToken("carol", id).status, GameTokenStatus::NotParticipant);
    EXPECT_EQ(auth.IssueGameToken("bob", "999").status, GameTokenStatus::BattleNotFound);
}


// Токен игры 2 не подходит к игре 1.
// Пользовательский токен не годится вместо игрового, и наоборот.
TEST_F(JwtAuthTest, TokenOfAnotherGameOrKindIsRejected)
{
    EXPECT_FALSE(jwt.Verify(jwt.IssueGameToken("alice", "2"), "1"));
    // пользовательский токен не годится для игры, а игровой - для входа
    EXPECT_FALSE(jwt.Verify(jwt.IssueUserToken("alice"), "1"));
    EXPECT_FALSE(auth.Authenticate(jwt.IssueGameToken("alice", "1")).has_value());
}

// Токен, подписанный чужим секретом, отвергается.
// Строка, которая вообще не JWT, тоже отвергается и ничего не роняет.
TEST_F(JwtAuthTest, ForgedSignatureIsRejected)
{
    JwtService attacker{"another-secret-that-server-does-not-know"};
    EXPECT_FALSE(jwt.Verify(attacker.IssueGameToken("alice", "1"), "1"));
    EXPECT_FALSE(jwt.Verify("not-a-jwt", "1"));
}

// Просроченный токен отвергается. Срок задан -60 секунд,
// то есть он истёк уже в момент выдачи, и ждать не нужно.
TEST_F(JwtAuthTest, ExpiredTokenIsRejected)
{
    // отрицательный срок жизни: токен просрочен сразу, ждать не нужно
    const auto expired = jwt.IssueGameToken("alice", "1", std::chrono::seconds(-60));
    EXPECT_FALSE(jwt.Verify(expired, "1"));
}

// Endpoint отвергает сообщение без токена и с токеном другой игры:
// очередь остаётся пустой. С правильным токеном сообщение попадает в очередь.
TEST_F(JwtAuthTest, EndpointAcceptsOnlyMessagesWithValidToken)
{
    GameRegistry games;
    auto queue = std::make_shared<BlockingQueue>();
    games.Add("1", queue);
    Endpoint endpoint(games, jwt);

    EXPECT_EQ(endpoint.handle(MessageWithToken("")), HandleResult::Unauthorized);
    EXPECT_EQ(endpoint.handle(MessageWithToken(jwt.IssueGameToken("alice", "2"))),
              HandleResult::Unauthorized);
    EXPECT_TRUE(queue->empty()); // в очередь игры ничего не попало

    EXPECT_EQ(endpoint.handle(MessageWithToken(jwt.IssueGameToken("alice", "1"))),
              HandleResult::Accepted);
    EXPECT_FALSE(queue->empty());
}
