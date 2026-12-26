커서가 이 줄에 있습니다

# 수식

처음 세 절의 수식을 GitHub는 수식으로 보여줍니다. 플러그인은 아직 수식을 그리지 않고
쓴 그대로 둡니다. 따라서 수식 안의 `*`와 `_`가 기울임이나 굵게로 바뀌지 않습니다.

## 문단: `$$`

$$a_1 * b_1 + a_2 * b_2 = \sum_{i=1}^{2} a_i * b_i$$

$$
\int_0^1 x^2 \, dx = \frac{1}{3}
$$

$$
\begin{pmatrix} a & b \\ c & d \end{pmatrix}
\begin{pmatrix} x \\ y \end{pmatrix}
$$

## 문장 안

넓이는 $`\pi * r^2 * h_1`$ , 제곱근은 $`\sqrt{x_1 * x_2}`$.

## 코드 블록

```math
\lim_{n \to \infty} \left( 1 + \frac{1}{n} \right)^n = e
```

## 보통 글자로 다루는 것

가격: $5와 $10, $a*b*c$

- $$ 목록 안 *기울임* $$

$$ 링크 포함 [링크](https://example.com) *기울임* $$
