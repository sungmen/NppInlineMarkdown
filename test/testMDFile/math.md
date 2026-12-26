The caret is on this line

# Math

GitHub shows the formulas of the first three sections as math. The plugin does not draw formulas yet:
it leaves them as written, so that `*` and `_` in them do not become italic or bold.

## Paragraph with `$$`

$$a_1 * b_1 + a_2 * b_2 = \sum_{i=1}^{2} a_i * b_i$$

$$
\int_0^1 x^2 \, dx = \frac{1}{3}
$$

$$
\begin{pmatrix} a & b \\ c & d \end{pmatrix}
\begin{pmatrix} x \\ y \end{pmatrix}
$$

## In a sentence

The area is $`\pi * r^2 * h_1`$ and the root is $`\sqrt{x_1 * x_2}`$.

## Code block

```math
\lim_{n \to \infty} \left( 1 + \frac{1}{n} \right)^n = e
```

## Handled as normal text

Price: $5 and $10, $a*b*c$

- $$ in a list *italic* $$

$$ with a link [link](https://example.com) *italic* $$
