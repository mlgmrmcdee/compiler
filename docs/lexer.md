# Lexical analyzer

Variant: 321411
Individual number: 92

Sources:
- Methodological instructions, sections 2.3 and 5.
- Sample coursework, printed pages 14-15.

TW and TL preserve the exact sample order.

Table numbering:
1 - TW
2 - TL
3 - TN
4 - TI

Auxiliary token classes:
6 - Boolean constants
7 - Newline

Comments do not produce tokens.
Newline significance is resolved by the future parser.

Scanner states:
H - initial state
I - identifier or reserved word
N - numeric candidate
C - comment
O - separator
ER - lexical error
V - end of input

Numeric validation checks the base or the real-number
structure, followed by checked conversion.

The scanner performs lexical analysis only.