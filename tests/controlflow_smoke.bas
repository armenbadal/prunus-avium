SUB Pick(x AS REAL) AS REAL
  IF x < 0 THEN
    RETURN 1
  END IF
  FOR i = 1 TO 3
    IF i = 2 THEN
      RETURN i
    END IF
  END FOR
  RETURN 0
END SUB

SUB Main
  DIM flag AS BOOL
  DIM i AS REAL
  DIM total AS REAL
  LET flag = TRUE

  IF flag THEN
    LET total = 1
  ELSEIF NOT flag THEN
    LET total = 2
  ELSE
    LET total = 3
  END IF

  WHILE i < 3
    LET i = i + 1
    LET total = total + i
  END WHILE

  FOR j = 1 TO 3
    LET total = total + j
  END FOR

  FOR k = 3 TO 1 STEP -1
    LET total = total + k
  END FOR

  FOR outer = 1 TO 2
    FOR inner = 1 TO 2
      LET total = total + 1
    END FOR
  END FOR
END SUB
