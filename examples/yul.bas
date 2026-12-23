' ============================================================================
' PRG32-BASIC WINTER VILLAGE DIORAMA ("PRESEPE LAICO")
' ============================================================================
' Uses ONLY WHILE/WEND loops and parameterless RND() in [0, 1).
'
' SCENE LAYOUT (320 x 200):
'   (0,0) --------------------------------------------------> X (319)
'     |         HAPPY HOLIDAYS!
'     |           PRG32-BASIC              \ * (Shooting Star) (Moon)
'     |        /\       /^\       /\     <-- Mountains & Distant Pine
'     |      /____\    /_|_\    /____\
'     |  /^\ [Mill]O~~/  |  \  [Chalet]  <-- Pines, Mill + Race, Chalet
'     |  /_\[====]~~~/ [___] \  (o)      <-- Bridge, Lamp, Path, Snowman
'     v  |==|  [Well]  ~~~~~~~~ (Pond)   <-- Split-Rail Fence & Stone Well
'   Y (199)
' ============================================================================

' --- 1. PARTICLE ARRAYS ---
NUM_STARS = 35
DIM stx(35)
DIM sty(35)

NUM_SMOKE = 16
DIM smx(16)
DIM smy(16)
DIM smage(16)
DIM smphase(16)

NUM_SNOW = 55
DIM snx(55)
DIM sny(55)
DIM snsp(55)

' --- 2. INITIALIZE PARTICLES ---
i = 0
WHILE i < NUM_STARS
  stx(i) = INT(RND() * 320)
  sty(i) = INT(RND() * 85)
  i = i + 1
WEND

i = 0
WHILE i < NUM_SMOKE
  smage(i) = INT(RND() * 64)
  smphase(i) = INT(RND() * 360)
  IF i < 8 THEN
    smx(i) = 62
    smy(i) = 92 - INT(smage(i) / 2)
  ELSE
    smx(i) = 266
    smy(i) = 114 - INT(smage(i) / 2)
  END IF
  i = i + 1
WEND

i = 0
WHILE i < NUM_SNOW
  snx(i) = INT(RND() * 320)
  sny(i) = INT(RND() * 200)
  snsp(i) = 1 + INT(RND() * 2)
  i = i + 1
WEND

frame = 0

' ============================================================================
' 3. MAIN ANIMATION LOOP
' ============================================================================
WHILE 1
  frame = frame + 1

  ' --------------------------------------------------------------------------
  ' PHASE A: UPDATE PARTICLES
  ' --------------------------------------------------------------------------
  i = 0
  WHILE i < NUM_SMOKE
    smage(i) = smage(i) + 1
    IF frame MOD 2 = 0 THEN
      smy(i) = smy(i) - 1
      IF i < 8 THEN
        smx(i) = smx(i) + SIN((frame * 3) + smphase(i))
      ELSE
        smx(i) = smx(i) + SIN((frame * 2) + smphase(i))
      END IF
    END IF

    IF smage(i) > 64 THEN
      smage(i) = 0
      smphase(i) = INT(RND() * 360)
      IF i < 8 THEN
        smx(i) = 62
        smy(i) = 92
      ELSE
        smx(i) = 266
        smy(i) = 114
      END IF
    END IF
    i = i + 1
  WEND

  i = 0
  WHILE i < NUM_SNOW
    sny(i) = sny(i) + snsp(i)
    snx(i) = snx(i) + SIN((frame * 2) + (i * 19))
    IF sny(i) >= 200 THEN
      sny(i) = 0
      snx(i) = INT(RND() * 320)
    END IF
    IF snx(i) < 0 THEN snx(i) = snx(i) + 320
    IF snx(i) >= 320 THEN snx(i) = snx(i) - 320
    i = i + 1
  WEND

  ' --------------------------------------------------------------------------
  ' PHASE B: RENDER SCENE (BACK TO FRONT)
  ' --------------------------------------------------------------------------

  ' [1] TWILIGHT SKY, STARS & SHOOTING STAR
  CLS 1
  i = 0
  WHILE i < NUM_STARS
    sc = 15
    IF (frame + i * 7) MOD 20 < 6 THEN sc = 7
    PSET stx(i), sty(i), sc
    i = i + 1
  WEND

  ss = frame MOD 180
  IF ss < 12 THEN
    sx1 = 235 + (ss * 4)
    sy1 = 36 + (ss * 2)
    LINE sx1, sy1, sx1 - 10, sy1 - 5, 7
    LINE sx1, sy1, sx1 - 5, sy1 - 2, 15
    PSET sx1, sy1, 14
  END IF

  ' Crescent moon
  CIRCLE 278, 26, 9, 14, 14
  CIRCLE 274, 24, 8, 1, 1

  ' [2] DISTANT MOUNTAINS
  TRI 95, 72, 35, 134, 155, 134, 8, 8
  TRI 95, 72, 75, 93, 115, 93, 15, 15

  TRI 215, 78, 160, 134, 270, 134, 8, 8
  TRI 215, 78, 197, 96, 233, 96, 15, 15

  ' [3] ROLLING SNOWY HILLS
  ELLIPSE 70, 148, 120, 26, 7, 15
  ELLIPSE 250, 150, 120, 26, 7, 15
  RECT 0, 142, 320, 58, 15, 15

  ' [4] BACKGROUND ALPINE PINE TREES
  RECT 177, 131, 3, 5, 6, 6
  TRI 178, 113, 170, 131, 186, 131, 2, 2
  TRI 178, 113, 174, 120, 182, 120, 15, 15

  RECT 22, 144, 4, 8, 6, 6
  TRI 24, 126, 10, 144, 38, 144, 2, 2
  TRI 24, 114, 13, 130, 35, 130, 2, 2
  TRI 24, 103, 16, 117, 32, 117, 2, 2
  TRI 24, 103, 19, 111, 29, 111, 15, 15
  LINE 14, 129, 19, 123, 15
  LINE 34, 129, 29, 123, 15
  LINE 11, 143, 16, 137, 15
  LINE 37, 143, 32, 137, 15

  ' [5] PERSPECTIVE STREAM, MILL RACE, FROZEN POND & STEPPING STONES
  TRI 154, 132, 146, 132, 136, 200, 9, 9
  TRI 154, 132, 136, 200, 174, 200, 9, 9
  TRI 148, 146, 114, 161, 144, 166, 9, 9
  TRI 114, 161, 114, 167, 144, 166, 9, 9
  ELLIPSE 218, 185, 22, 7, 3, 11

  ELLIPSE 246, 160, 4, 1, 8, 7
  ELLIPSE 234, 163, 4, 1, 8, 7
  ELLIPSE 220, 164, 4, 1, 8, 7
  ELLIPSE 206, 162, 4, 1, 8, 7
  ELLIPSE 193, 160, 4, 1, 8, 7

  ' [6] STONE ARCH FOOTBRIDGE & WOODEN SIGNPOST
  RECT 132, 154, 44, 7, 8, 7
  'ARC 154, 161, 9, 0, 180, 8
  CIRCLE 154, 161, 8, 9, 9
  LINE 132, 150, 176, 150, 6
  LINE 136, 150, 136, 154, 6
  LINE 154, 150, 154, 154, 6
  LINE 172, 150, 172, 154, 6

  LINE 191, 145, 191, 157, 6
  RECT 187, 146, 9, 3, 6, 15
  PSET 196, 147, 6

  ' [7] WROUGHT-IRON VILLAGE STREETLAMP
  lc = 14
  IF INT(frame / 6) MOD 9 = 0 THEN lc = 15
  ELLIPSE 181, 157, 10, 2, 14, 14
  RECT 178, 155, 6, 2, 8, 8
  RECT 179, 153, 4, 2, 8, 8
  LINE 181, 137, 181, 153, 8
  LINE 178, 137, 184, 137, 8
  RECT 178, 131, 7, 6, 8, lc
  LINE 181, 131, 181, 136, 8
  TRI 181, 127, 176, 131, 186, 131, 8, 8
  PSET 181, 126, 8

  ' Independent firelight colors
  wc1 = 14
  IF INT(frame / 7) MOD 5 = 0 THEN wc1 = 12
  wc2 = 14
  IF INT((frame + 19) / 11) MOD 4 = 0 THEN wc2 = 12
  wc3 = 14
  IF INT((frame + 41) / 13) MOD 6 = 0 THEN wc3 = 12

  ' [8] LEFT BUILDING: TWO-STORY ALPINE MILL HOUSE
  RECT 60, 94, 6, 18, 8, 4
  RECT 52, 132, 66, 24, 8, 7
  RECT 56, 118, 58, 15, 8, 6
  TRI 85, 100, 48, 118, 122, 118, 15, 8
  LINE 85, 100, 48, 118, 15
  LINE 85, 100, 122, 118, 15

  CIRCLE 85, 111, 4, 6, wc1
  RECT 64, 122, 10, 7, 15, 14
  RECT 96, 122, 10, 7, 15, wc2
  RECT 64, 141, 9, 15, 8, 6
  RECT 82, 138, 12, 9, 6, wc1
  LINE 88, 138, 88, 146, 6

  ' [9] MILL WATERWHEEL WITH PADDLES
  wx = 122
  wy = 150
  wr = 13
  ang = (frame * 2) MOD 360
  CIRCLE wx, wy, wr, 6
  CIRCLE wx, wy, wr - 3, 6
  sp = 0
  WHILE sp < 8
    a = ang + (sp * 45)
    dx = COS(a) * (wr + 2)
    dy = SIN(a) * (wr + 2)
    LINE wx, wy, wx + dx, wy + dy, 6
    sp = sp + 1
  WEND
  CIRCLE wx, wy, 4, 8, 7
  PSET wx - 6 + INT(RND() * 14), wy + wr + INT(RND() * 3), 3
  PSET wx - 8 + INT(RND() * 16), wy + wr + 1 + INT(RND() * 3), 15
  PSET wx - 4 + INT(RND() * 10), wy + wr + INT(RND() * 2), 15

  ' [10] BOTTOM-LEFT FOREGROUND: SPLIT-RAIL FENCE & STONE VILLAGE WELL
  ' Split-rail timber fence along the snowy bank (x = 12..58, y = 166..176)
  '   |===|===|===|  <-- Timber posts with snow caps & angled rails
  LINE 12, 169, 58, 173, 6
  LINE 12, 173, 58, 177, 6
  fp = 0
  WHILE fp < 4
    fx = 14 + (fp * 14)
    fy = 166 + fp
    RECT fx, fy, 2, 11, 6, 6
    PSET fx, fy - 1, 15
    PSET fx + 1, fy - 1, 15
    fp = fp + 1
  WEND

  ' Stone village well with pitched snow-covered roof & hanging bucket (x = 84)
  '     /_\      <-- Snow-dusted shingled roof
  '    | o |     <-- Timber support posts & hanging wooden bucket
  '   [=====]    <-- Circular stone well curb
  wellx = 84
  welly = 182
  ' Stone well base & dark water rim
  RECT wellx - 9, welly, 18, 8, 8, 7
  ELLIPSE wellx, welly, 9, 2, 8, 0
  LINE wellx - 9, welly + 4, wellx + 9, welly + 4, 8
  LINE wellx - 3, welly, wellx - 3, welly + 4, 8
  LINE wellx + 4, welly + 4, wellx + 4, welly + 8, 8
  ' Wooden roof posts & crossbeam
  LINE wellx - 7, welly - 11, wellx - 7, welly, 6
  LINE wellx + 7, welly - 11, wellx + 7, welly, 6
  LINE wellx - 7, welly - 9, wellx + 7, welly - 9, 6
  ' Rope & small wooden bucket
  LINE wellx, welly - 9, wellx, welly - 4, 7
  RECT wellx - 2, welly - 4, 4, 3, 6, 6
  ' Pitched well roof with snow trim
  TRI wellx, welly - 18, wellx - 11, welly - 11, wellx + 11, welly - 11, 15, 6
  LINE wellx, welly - 18, wellx - 11, welly - 11, 15
  LINE wellx, welly - 18, wellx + 11, welly - 11, 15

  ' [11] RIGHT BUILDING: WIDE LOW STONE CHALET WITH WOODPILE
  RECT 263, 116, 7, 18, 8, 7
  RECT 206, 136, 62, 20, 8, 7
  TRI 232, 121, 200, 136, 274, 136, 15, 6
  LINE 232, 121, 200, 136, 15
  LINE 232, 121, 274, 136, 15

  RECT 248, 143, 9, 13, 8, 6
  'ARC 252, 143, 4, 0, 180, 14
  RECT 214, 141, 18, 8, 6, wc3
  LINE 220, 141, 220, 148, 6
  LINE 226, 141, 226, 148, 6

  CIRCLE 271, 154, 2, 8, 6
  CIRCLE 275, 154, 2, 8, 6
  CIRCLE 273, 151, 2, 8, 6

  ' [12] SNOWMAN BESIDE THE FROZEN POND
  sx = 258
  CIRCLE sx, 182, 7, 7, 15
  CIRCLE sx, 172, 5, 7, 15
  CIRCLE sx, 164, 4, 7, 15
  RECT sx - 4, 167, 8, 2, 4, 4
  LINE sx + 2, 168, sx + 4, 173, 4
  PSET sx - 2, 163, 0
  PSET sx + 1, 163, 0
  LINE sx - 1, 165, sx - 5, 165, 12
  PSET sx, 171, 0
  PSET sx, 174, 0
  LINE sx - 5, 171, sx - 11, 167, 6
  LINE sx + 5, 171, sx + 11, 167, 6

  ' [13] RISING CHIMNEY SMOKE
  i = 0
  WHILE i < NUM_SMOKE
    sc = 7
    rad = 2
    IF smage(i) > 36 THEN
      sc = 8
      rad = 3
    END IF
    CIRCLE smx(i), smy(i), rad, sc, sc
    i = i + 1
  WEND

  ' [14] FALLING SNOWFLAKES
  i = 0
  WHILE i < NUM_SNOW
    PSET snx(i), sny(i), 15
    i = i + 1
  WEND

  ' [15] GREETING BANNER
  TEXT 100, 12, "HAPPY HOLIDAYS!", 15, 1
  TEXT 116, 24, "PRG32-BASIC", 14, 1
WEND
