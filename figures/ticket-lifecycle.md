# Ticket lifecycle

The main path shows one group. A partial refund invalidates only the selected passes. Each released seat is reconsidered for waiting passengers.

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
    Search["Select an upcoming journey"]:::client --> Seats{"Seats for everyone<br/>on every leg?"}:::core
    Seats -->|Yes| Hold["Hold all requested seats"]:::core
    Seats -->|Direct coach full| Wait["Join the waiting list"]:::read
    Wait -->|Whole group fits| Issued
    Hold -->|Confirm in time| Issued["Issue one pass per rider<br/>per coach"]:::client
    Hold -->|Expire or release| Release["Free held seats<br/>and review queue"]:::data
    Issued -->|Before first check-in| Change["Exchange journey<br/>and record fare difference"]:::read
    Issued -->|At the gate| Gate{"Pass, coach and<br/>time valid?"}:::core
    Issued -->|Unused before departure| Refund["Refund selected tickets<br/>and void their passes"]:::read
    Change --> Reissue["Void old passes<br/>and issue replacements"]:::data
    Gate -->|Yes| Board["Record check-in"]:::client
    Gate -->|No| Refuse["Reject scan"]:::stop
    Refund --> Free["Release seats<br/>and review queue"]:::data
    Board -->|Before departure| Undo["Correct a mistaken scan<br/>and log the reversal"]:::read
    Board -->|Coach departs| Travel["Used ticket<br/>Keep travel history"]:::data
    classDef client fill:#D7F3EB,stroke:#087362,color:#153535,stroke-width:1.5px
    classDef core fill:#DFECF8,stroke:#35627B,color:#153535,stroke-width:1.5px
    classDef read fill:#F4F7FA,stroke:#627581,color:#163033,stroke-width:1.4px
    classDef data fill:#FDF0D7,stroke:#A86818,color:#3D301D,stroke-width:1.5px
    classDef stop fill:#FFF1ED,stroke:#AA4F3C,color:#642A1E,stroke-width:1.5px
    linkStyle default stroke:#3B5558,stroke-width:1.8px
```
