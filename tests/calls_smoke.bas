SUB IsEven(n AS REAL) AS BOOL
  IF n = 0 THEN
    RETURN TRUE
  END IF
  RETURN IsOdd(n - 1)
END SUB

SUB IsOdd(n AS REAL) AS BOOL
  IF n = 0 THEN
    RETURN FALSE
  END IF
  RETURN IsEven(n - 1)
END SUB

SUB Fact(n AS REAL) AS REAL
  IF n <= 1 THEN
    RETURN 1
  END IF
  RETURN n * Fact(n - 1)
END SUB

SUB Sum3(a AS REAL, b AS REAL, c AS REAL) AS REAL
  RETURN a + b + c
END SUB

SUB Gcd(x AS REAL, y AS REAL) AS REAL
  WHILE x * y <> 0
    IF x > y THEN
      LET x = x - y
    ELSE
      LET y = y - x
    END IF
  END WHILE
  RETURN x + y
END SUB

SUB Note(x AS REAL)
  DIM y AS REAL
  LET y = x + 1
END SUB

SUB Main
  DIM result AS REAL
  DIM flag AS BOOL
  LET flag = IsEven(10)
  LET result = Sum3(Gcd(18, 192), Fact(5), 1)
  CALL Note result
END SUB
