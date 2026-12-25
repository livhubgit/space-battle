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
