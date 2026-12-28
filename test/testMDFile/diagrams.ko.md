커서가 이 줄에 있습니다. 다이어그램 안으로 옮기면 코드가 보입니다.

# 다이어그램

## 순서도

```mermaid
graph LR
  A[시작] --> B{ 맞나? }
  B -->|예| C[그리기]
  B -->|아니오| D[코드 표시]
```

## 시퀀스, 콜아웃 안

> [!TIP]
>
> ```mermaid
> sequenceDiagram
>   participant E as 편집창
>   participant B as 브라우저
>   E->>B: 그리기
>   B-->>E: 그림
> ```

## 클래스

```mermaid
classDiagram
  Shape <|-- Circle
  Shape <|-- Square
  Shape : +area() double
```

## 상태

```mermaid
stateDiagram-v2
  [*] --> 꺼짐
  꺼짐 --> 켜짐
  켜짐 --> [*]
```

## 간트

```mermaid
gantt
  title 일정
  dateFormat YYYY-MM-DD
  section 작업
  설계 :a, 2026-01-01, 5d
  구현 :after a, 7d
```

## 원

```mermaid
pie title 비율
  "A" : 60
  "B" : 40
```

## 문법이 틀려 코드로 보이는 것

```mermaid
graph LR
  A --> ]]]
```
