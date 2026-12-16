# System architecture

Both clients use one model. A saved candidate replaces live state only after the write succeeds.

```mermaid
---
config:
  theme: base
  themeCSS: ".edgeLabel rect, .edgeLabel .labelBkg {opacity:1!important; fill:white!important;} .edgeLabel text {paint-order:stroke; stroke:white; stroke-width:4px; stroke-linejoin:round;}"
  htmlLabels: false
  themeVariables:
    fontFamily: Segoe UI, Arial, sans-serif
    fontSize: 16px
    lineColor: "#334E52"
    edgeLabelBackground: "#FFFFFF"
  flowchart:
    htmlLabels: false
    curve: linear
    rankSpacing: 47
    nodeSpacing: 28
    padding: 12
---
flowchart TB
    Console["Console<br/>cli/main.cpp"]:::client
    Desktop["Qt 6 Widgets<br/>app/"]:::client
    Console -->|Local session| API
    Desktop -->|Local session| API
    API["C++17 domain<br/>Desk and State"]:::core
    API -->|Read| Query["Journey search<br/>Seat availability"]:::read
    API -->|Change| Action["Sale and check-in<br/>Refund and exchange"]:::core
    API -->|Read| Reports["Service reports<br/>Activity ledger"]:::read
    Action -->|Candidate| Validate["Validate references,<br/>seats and fares"]:::core
    Validate -->|Valid| Store["Save callback<br/>Qt or standard C++"]:::core
    Store -->|Replace file| StateFile[("desk.json")]:::data
    StateFile -->|On success| Live["Publish new state"]:::client
    StateFile -->|Regenerate| Views["shifts.csv<br/>waitlist.csv"]:::data
    Validate -->|Rejected| Keep["Retain prior state"]:::stop
    Store -->|Write failed| Keep
    classDef client fill:#D7F3EB,stroke:#087362,color:#153535,stroke-width:1.5px
    classDef core fill:#DFECF8,stroke:#35627B,color:#153535,stroke-width:1.5px
    classDef read fill:#F4F7FA,stroke:#627581,color:#163033,stroke-width:1.4px
    classDef data fill:#FDF0D7,stroke:#A86818,color:#3D301D,stroke-width:1.5px
    classDef stop fill:#FFF1ED,stroke:#AA4F3C,color:#642A1E,stroke-width:1.5px
    linkStyle default stroke:#3B5558,stroke-width:1.8px
```
