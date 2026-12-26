The caret is on this line. Move it into a diagram to see its code.

# Diagrams

## Flowchart

```mermaid
graph LR
  A[Start] --> B{ Valid? }
  B -->|yes| C[Draw]
  B -->|no| D[Show code]
```

## Sequence, in a callout

> [!TIP]
>
> ```mermaid
> sequenceDiagram
>   participant E as Editor
>   participant B as Browser
>   E->>B: draw
>   B-->>E: picture
> ```

## Class

```mermaid
classDiagram
  Shape <|-- Circle
  Shape <|-- Square
  Shape : +area() double
```

## State

```mermaid
stateDiagram-v2
  [*] --> Off
  Off --> On
  On --> [*]
```

## Gantt

```mermaid
gantt
  title Plan
  dateFormat YYYY-MM-DD
  section Work
  Design :a, 2026-01-01, 5d
  Build :after a, 7d
```

## Pie

```mermaid
pie title Share
  "A" : 60
  "B" : 40
```

## Not valid, so the code is shown

```mermaid
graph LR
  A --> ]]]
```
