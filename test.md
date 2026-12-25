```mermaid

flowchart TB
    player(["Игрок<br/>[Человек]<br/>Участвует в боях и турнирах"])
    organizer(["Организатор турнира<br/>[Человек]<br/>Игрок, создавший турнир"])
    platform["Платформа «Космический бой»<br/>[Программная система]<br/>Турниры, бои, рейтинги, уведомления"]
    mailsvc["Почтовый и push-провайдер<br/>[Внешняя система]<br/>Доставка уведомлений"]

    player -->|"Смотрит турниры и результаты,<br/>подаёт заявки, играет через Агента"| platform
    organizer -->|"Создаёт турниры,<br/>решает по заявкам"| platform
    platform -->|"Отправляет уведомления"| mailsvc
    mailsvc -.->|"Доставляет письма и push"| player

    classDef person fill:#08427b,stroke:#052e56,color:#fff
    classDef sys fill:#1168bd,stroke:#0b4884,color:#fff
    classDef ext fill:#8a8a8a,stroke:#5f5f5f,color:#fff
    class player,organizer person
    class platform sys
    class mailsvc ext

```


```mermaid
flowchart LR
    player(["Игрок"])

    subgraph clients["Приложения игрока"]
        web["Веб-приложение<br/>[SPA]<br/>Турниры, заявки, результаты,<br/>просмотр боёв, рейтинги"]
        agent["Агент<br/>[Десктоп-приложение]<br/>Запускает алгоритм игрока,<br/>шлёт приказы, получает состояние"]
    end

    subgraph edge["Точки входа"]
        gw["API Gateway<br/>[HTTP]<br/>Единый вход, проверка JWT,<br/>ограничение частоты запросов"]
        agw["Шлюз агентов<br/>[WebSocket]<br/>Принимает приказы Агентов,<br/>раздаёт состояние боя"]
    end

    subgraph services["Микросервисы"]
        users["Сервис пользователей<br/>[REST]<br/>Регистрация, вход, профили"]
        tour["Сервис турниров<br/>[REST]<br/>Турниры, заявки, результаты"]
        battles["Сервис боёв<br/>[REST]<br/>Бои, участники,<br/>выдача игрового JWT"]
        rating["Сервис рейтингов<br/>[REST]<br/>Рейтинги игроков и турниров"]
        replay["Сервис записей боёв<br/>[REST]<br/>Хранение и выдача записей"]
        notif["Сервис уведомлений<br/>[REST]<br/>Уведомления в приложении<br/>и отправка внешним провайдерам"]
    end

    usersdb[("БД пользователей")]
    tourdb[("БД турниров")]
    battlesdb[("БД боёв")]
    ratingdb[("БД рейтингов")]
    replaystore[("Объектное хранилище<br/>записей боёв")]
    notifdb[("БД уведомлений")]
    mailsvc["Почтовый и push-провайдер<br/>[Внешняя система]"]

    player --> web
    player --> agent
    web -->|"HTTPS, JSON"| gw
    agent -->|"WebSocket, игровой JWT"| agw

    gw --> users
    gw --> tour
    gw --> battles
    gw --> rating
    gw --> replay
    gw --> notif
    tour -->|"REST: создать бой турнира"| battles

    users --> usersdb
    tour --> tourdb
    battles --> battlesdb
    rating --> ratingdb
    replay --> replaystore
    notif --> notifdb
    notif -->|"HTTPS"| mailsvc

    classDef person fill:#08427b,stroke:#052e56,color:#fff
    classDef cont fill:#438dd5,stroke:#2e6295,color:#fff
    classDef db fill:#6b8e23,stroke:#4a6318,color:#fff
    classDef ext fill:#8a8a8a,stroke:#5f5f5f,color:#fff
    class player person
    class web,agent,gw,agw,users,tour,battles,rating,replay,notif cont
    class usersdb,tourdb,battlesdb,ratingdb,replaystore,notifdb db
    class mailsvc ext

```


```mermaid
flowchart LR
    agw["Шлюз агентов"]
    game["Игровой сервер<br/>[C++, stateful]<br/>Вычисляет бои"]
    battles["Сервис боёв"]
    tour["Сервис турниров"]
    rating["Сервис рейтингов"]
    replay["Сервис записей боёв"]
    notif["Сервис уведомлений"]

    t_cmd{{"game.commands<br/>ключ: game_id"}}
    t_state{{"game.state<br/>ключ: game_id"}}
    t_battle{{"battle.events<br/>ключ: battle_id"}}
    t_result{{"battle.results<br/>ключ: battle_id"}}
    t_tour{{"tournament.events<br/>ключ: tournament_id"}}

    agw -->|"приказ Агента"| t_cmd --> game
    game -->|"состояние боя"| t_state
    t_state --> agw
    t_state --> replay

    battles -->|"BattleScheduled,<br/>BattleStartingSoon"| t_battle
    t_battle --> game
    t_battle --> notif

    game -->|"BattleFinished"| t_result
    t_result --> battles
    t_result --> tour
    t_result --> rating
    t_result --> replay
    t_result --> notif

    tour -->|"TournamentInvitation,<br/>ApplicationDecided,<br/>TournamentFinished"| t_tour
    t_tour --> notif
    t_tour --> rating

    classDef cont fill:#438dd5,stroke:#2e6295,color:#fff
    classDef topic fill:#f5a623,stroke:#b87500,color:#000
    class agw,game,battles,tour,rating,replay,notif cont
    class t_cmd,t_state,t_battle,t_result,t_tour topic