```mermaid
flowchart TB
    player(["Игрок<br/>[Чуууеловек]<br/>Участвует в боях и турнирах"])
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
