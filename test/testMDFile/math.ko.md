커서가 이 줄에 있습니다

# 수식

`$$` 사이의 문단과 `math` 코드 블록은 창 가운데에 수식으로 보입니다. 목록 안에서는 항목의 글이 시작하는 자리에 보입니다.
커서를 수식에 놓으면 그 위에 원문이 보입니다.

## 문단: `$$`

$$a_1 * b_1 + a_2 * b_2 = \sum_{i=1}^{2} a_i * b_i$$

$$
\int_0^1 x^2 \, dx = \frac{1}{3}
$$

$$
\begin{pmatrix} a & b \\ c & d \end{pmatrix}
\begin{pmatrix} x \\ y \end{pmatrix}
$$

> $$\sqrt{x^2 + y^2} \le |x| + |y|$$

$$
f(x) = \begin{cases} 1 & \text{만약 } x > 0 \\ 0 & \text{그 밖에} \end{cases} \tag{1}
$$

$$\ce{2H2 + O2 -> 2H2O} \qquad {\color{red}\cancel{x}} \qquad \mathbb{R}, \mathcal{L}, \hat{y}, \vec{v}$$

실선과 점선이 있는 표:

$$
\begin{array}{|c|c:c|} \hline n & x & y \\ \hline 1 & 2 & 3 \\ \hdashline 4 & 5 & 6 \\ \hline \end{array}
$$

## 목록 안

- $$a^2 + b^2 = c^2$$
- 항목 안의 문단

  $$
  \sum_{i=1}^{n} i = \frac{n(n+1)}{2}
  $$

## 한 문단에 여러 개

사이에 빈칸이나 줄바꿈만 있습니다. 커서를 하나에 놓으면 그 위에 모두 원문이 보입니다.

$$x = 1$$
$$y = \sqrt{2}$$

## 문장 안

GitHub는 이것도 수식으로 그립니다. 플러그인은 쓴 그대로 두며, `*`와 `_`를 기울임이나 굵게로 바꾸지 않습니다.

넓이는 $`\pi * r^2 * h_1`$ , 제곱근은 $`\sqrt{x_1 * x_2}`$.

## 코드 블록

```math
\lim_{n \to \infty} \left( 1 + \frac{1}{n} \right)^n = e
```

GitHub에도 올릴 수식은 코드 블록이 안전합니다. GitHub는 `$$` 사이에서 줄 중간의 `\\`, `\{`, `\,`의 역슬래시를 하나 빼고,
`- `나 `+ `로 시작하는 줄, `=`만 있는 줄에서는 수식이 끊깁니다. 목록에서는 여러 줄 수식 앞에 빈 줄을 두세요.

```math
\{ x \mid x > 0 \} \quad \begin{pmatrix} a & b \\ c & d \end{pmatrix}
```

## 그대로 두는 것: 문법이 틀리거나 문단에 다른 글이 있음

$$\frac{1$$

$$a *b*$$ 그리고 $$c *d*$$

## 보통 글자로 다루는 것

가격: $5와 $10, $a*b*c$

$$ 링크 포함 [링크](https://example.com) *기울임* $$
