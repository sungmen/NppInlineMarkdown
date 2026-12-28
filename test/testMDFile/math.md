The caret is on this line

# Math

A paragraph between `$$` and a `math` code block are shown as formulas, centered in the window or, in a list, at the text of the item.
Put the caret on one to see its source above it.

## Paragraph with `$$`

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
f(x) = \begin{cases} 1 & \text{if } x > 0 \\ 0 & \text{otherwise} \end{cases} \tag{1}
$$

$$\ce{2H2 + O2 -> 2H2O} \qquad {\color{red}\cancel{x}} \qquad \mathbb{R}, \mathcal{L}, \hat{y}, \vec{v}$$

A table with solid and dashed lines:

$$
\begin{array}{|c|c:c|} \hline n & x & y \\ \hline 1 & 2 & 3 \\ \hdashline 4 & 5 & 6 \\ \hline \end{array}
$$

## In a list

- $$a^2 + b^2 = c^2$$
- A paragraph of an item

  $$
  \sum_{i=1}^{n} i = \frac{n(n+1)}{2}
  $$

## Several in a paragraph

Only spaces or line breaks are between them. With the caret on one, the source of all of them is shown above them.

$$x = 1$$
$$y = \sqrt{2}$$

## In a sentence

GitHub draws these too. The plugin leaves them as written, without making `*` and `_` italic or bold.

The area is $`\pi * r^2 * h_1`$ and the root is $`\sqrt{x_1 * x_2}`$.

## Code block

```math
\lim_{n \to \infty} \left( 1 + \frac{1}{n} \right)^n = e
```

A code block is the safe choice for GitHub: between `$$` it takes a backslash away from `\\` within a line, `\{` and `\,`,
and a line that starts with `- ` or `+ `, or is only `=`, ends the formula. In a list, put a blank line before a formula of several lines.

```math
\{ x \mid x > 0 \} \quad \begin{pmatrix} a & b \\ c & d \end{pmatrix}
```

## Left as written: not valid, or with other text in the paragraph

$$\frac{1$$

$$a *b*$$ and $$c *d*$$

## Handled as normal text

Price: $5 and $10, $a*b*c$

$$ with a link [link](https://example.com) *italic* $$
