SUB Main
  DIM x AS REAL
  DIM flag AS BOOL
  LET x = 1 + 2 * 3
  LET x = x \ 2
  LET x = x MOD 3
  LET x = x ^ 2
  LET flag = x < 3
  LET flag = flag AND TRUE
END SUB
