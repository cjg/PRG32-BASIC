' PRG32-BASIC WINTER VILLAGE

' Moving particles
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

' initialize particles
i = 0
WHILE i < NUM_STARS
  stx(i) = INT(RND() * 320)
  sty(i) = INT(RND() * 85)
  i = i + 1
WEND

i = 0
WHILE i < NUM_SMOKE
  smage(i) = INT(RND() * 64)
  smphase(i) = INT(RND() * 180)
  IF i < 8 THEN
    smx(i) = 92
    smy(i) = 88 - INT(smage(i) / 2)
  ELSE
    smx(i) = 213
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

' Reindeer state (runs back and forth across the foreground snow)
rx = 110
rdir = 1

frame = 0

keep_running = 1
display_fps = 0

' main animation loop
WHILE keep_running
  start = TICKS()
  frame = frame + 1

  ' update reindeer position & direction
  rx = rx + (rdir * 2)
  IF rx > 294 THEN
    rx = 294
    rdir = -1
  END IF
  IF rx < 26 THEN
    rx = 26
    rdir = 1
  END IF

  ' update particles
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
        smx(i) = 92
        smy(i) = 88
      ELSE
        smx(i) = 213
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

  ' render scene
  ' sky, twinkling stars and shooting star
  CLS 1
  i = 0
  WHILE i < NUM_STARS
    sc = 14
    IF (frame + i * 7) MOD 20 < 6 THEN sc = 7
    PSET stx(i), sty(i), sc
    i = i + 1
  WEND

  ' shooting star for 12 frames every 180
  ss = frame MOD 180
  IF ss < 12 THEN
    sx1 = 215 + (ss * 4)
    sy1 = 16 + (ss * 2)
    LINE sx1, sy1, sx1 - 10, sy1 - 5, 7
    LINE sx1, sy1, sx1 - 5, sy1 - 2, 15
    PSET sx1, sy1, 14
  END IF

  ' crescent moon
  CIRCLE 278, 26, 9, 14, 14
  CIRCLE 274, 24, 8, 1, 1

  ' mountains
  ' asymmetric alpine mountain range (3 varied peaks + shaded ridges)
  ' simple asymmetric mountains (one tall left peak, one smaller right peak)
  TRI 88, 64, 24, 134, 152, 134, 8, 8
  TRI 88, 64, 66, 88, 110, 88, 15, 15

  TRI 228, 86, 174, 134, 282, 134, 8, 8
  TRI 228, 86, 212, 100, 244, 100, 15, 15

  ' snow hills
  ELLIPSE 70, 148, 120, 26, 7, 15
  ELLIPSE 250, 150, 120, 26, 7, 15
  RECT 0, 142, 320, 58, 15, 15

  ' trees with snow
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

  ' stream, mill race and stepping stones
  ' Main narrow mountain stream
  TRI 154, 132, 149, 128, 135, 200, 9, 9
  TRI 153, 128, 136, 200, 174, 200, 9, 9
  ' Mill race channel placed just BELOW the bridge (y=161..167) so bridge piers sit on solid snow!
  TRI 144, 160, 114, 161, 142, 167, 9, 9
  TRI 114, 161, 114, 167, 142, 167, 9, 9
  ELLIPSE 218, 182, 22, 6, 3, 11

  ' wtepping stones
  ELLIPSE 246, 160, 4, 1, 8, 7
  ELLIPSE 234, 162, 4, 1, 8, 7
  ELLIPSE 220, 163, 4, 1, 8, 7
  ELLIPSE 206, 161, 4, 1, 8, 7
  ELLIPSE 193, 159, 4, 1, 8, 7
  ELLIPSE 181, 157, 4, 1, 8, 7

  ' distant pines in the middle
  RECT 142, 130, 2, 4, 6, 6
  TRI 143, 116, 137, 130, 149, 130, 2, 2
  TRI 143, 116, 140, 121, 146, 121, 15, 15

  RECT 156, 129, 3, 5, 6, 6
  TRI 157, 111, 149, 129, 165, 129, 2, 2
  TRI 157, 111, 153, 118, 161, 118, 15, 15

  RECT 167, 131, 2, 4, 6, 6
  TRI 168, 117, 162, 131, 174, 131, 2, 2
  TRI 168, 117, 165, 122, 171, 122, 15, 15

  ' bridge and sign post
  RECT 128, 140, 50, 7, 8, 7
  CIRCLE 151, 150, 9, 9, 9
  ARC 151, 150, 10, 11, 170, 8
  LINE 128, 135, 178, 135, 6
  LINE 132, 139, 132, 135, 6
  LINE 153, 139, 153, 135, 6
  LINE 174, 139, 174, 135, 6

  LINE 191, 145, 191, 157, 6
  RECT 187, 146, 9, 3, 6, 15
  PSET 196, 147, 6

  ' street lamp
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

  ' house firelight colors
  wc1 = 14
  IF INT(frame / 7) MOD 5 = 0 THEN wc1 = 12
  wc2 = 14
  IF INT((frame + 19) / 11) MOD 4 = 0 THEN wc2 = 12
  wc3 = 14
  IF INT((frame + 41) / 13) MOD 6 = 0 THEN wc3 = 12

  ' left building: two story mill house
  RECT 90, 90, 6, 18, 7, 4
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

  ' moving wheel watermill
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

  ' timber fence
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

  ' village well
  wellx = 84
  welly = 179
  RECT wellx - 9, welly, 18, 8, 8, 7
  ELLIPSE wellx, welly, 9, 2, 8, 0
  LINE wellx - 9, welly + 4, wellx + 9, welly + 4, 8
  LINE wellx - 3, welly, wellx - 3, welly + 4, 8
  LINE wellx + 4, welly + 4, wellx + 4, welly + 8, 8
  LINE wellx - 7, welly - 11, wellx - 7, welly, 6
  LINE wellx + 7, welly - 11, wellx + 7, welly, 6
  LINE wellx - 7, welly - 9, wellx + 7, welly - 9, 6
  LINE wellx, welly - 9, wellx, welly - 4, 7
  RECT wellx - 2, welly - 4, 4, 3, 6, 6
  TRI wellx, welly - 18, wellx - 11, welly - 11, wellx + 11, welly - 11, 15, 6
  LINE wellx, welly - 18, wellx - 11, welly - 11, 15
  LINE wellx, welly - 18, wellx + 11, welly - 11, 15

  ' right building
  RECT 210, 116, 7, 18, 7, 4
  RECT 206, 136, 62, 20, 8, 7
  TRI 232, 121, 200, 136, 274, 136, 15, 6
  LINE 232, 121, 200, 136, 15
  LINE 232, 121, 274, 136, 15

  RECT 247, 143, 10, 13, 8, 6
  ARC 252, 145, 6, 0, 180, 6, 6
  ARC 252, 145, 6, 0, 180, 8
  RECT 214, 141, 18, 8, 6, wc3
  LINE 220, 141, 220, 148, 6
  LINE 226, 141, 226, 148, 6

  CIRCLE 271, 154, 2, 8, 6
  CIRCLE 275, 154, 2, 8, 6
  CIRCLE 273, 151, 2, 8, 6

  ' snowman
  sx = 258
  CIRCLE sx, 179, 7, 7, 15
  CIRCLE sx, 169, 5, 7, 15
  CIRCLE sx, 161, 4, 7, 15
  RECT sx - 4, 164, 8, 2, 4, 4
  LINE sx + 2, 165, sx + 4, 170, 4
  PSET sx - 2, 160, 0
  PSET sx + 1, 160, 0
  LINE sx - 1, 162, sx - 5, 162, 12
  PSET sx, 168, 0
  PSET sx, 171, 0
  LINE sx - 5, 168, sx - 11, 164, 6
  LINE sx + 5, 168, sx + 11, 164, 6

  ' far-right alpine pine tree & leaning wooden sled (x = 282..314)
  ' Snow-dusted pine tree framing the right hillside (x=298)
  RECT 296, 148, 4, 8, 6, 6
  TRI 298, 130, 284, 148, 312, 148, 2, 2
  TRI 298, 118, 287, 134, 309, 134, 2, 2
  TRI 298, 107, 290, 121, 306, 121, 2, 2
  TRI 298, 107, 293, 115, 303, 115, 15, 15
  LINE 288, 133, 293, 127, 15
  LINE 308, 133, 303, 127, 15
  LINE 285, 147, 290, 141, 15
  LINE 311, 147, 306, 141, 15

  ' Wooden winter sled parked beside the snowman (x=282..294, y=174..184)
  LINE 282, 183, 293, 183, 8          ' Steel runner
  ARC 293, 181, 2, 270, 90, 8          ' Curved front runner tip
  LINE 284, 180, 284, 183, 6           ' Rear strut
  LINE 291, 180, 291, 183, 6           ' Front strut
  RECT 282, 178, 12, 2, 4, 4           ' Red-painted wooden seat

  ' reindeer running left and right
  gphase = (frame * 24) MOD 360
  rbounce = ABS(SIN(gphase)) * 2

  ' jump arc when crossing the stream
  leap = 0
  IF rx >= 108 AND rx <= 198 THEN
    dist = ABS(rx - 153)
    leap = INT(((45 - dist) * (45 - dist)) / 250)
  END IF

  ry = 191 - rbounce - leap
  leg1 = SIN(gphase) * 3
  leg2 = COS(gphase) * 3

  IF leap > 2 THEN
    ' Airborne leaping pose: hind legs trail backward, front knees tuck forward!
    ' Far-side bent legs (color 8)
    LINE rx - (rdir * 4), ry + 2, rx - (rdir * 8), ry + 4, 8
    LINE rx - (rdir * 8), ry + 4, rx - (rdir * 11), ry + 6, 8
    LINE rx + (rdir * 4), ry + 2, rx + (rdir * 8), ry + 3, 8
    LINE rx + (rdir * 8), ry + 3, rx + (rdir * 6), ry + 6, 8

    ' Body and tail
    ELLIPSE rx, ry, 7, 3, 6, 6
    PSET rx - (rdir * 8), ry - 2, 15
    PSET rx - (rdir * 7), ry - 2, 7

    ' Near-side bent legs (color 6)
    LINE rx - (rdir * 5), ry + 2, rx - (rdir * 9), ry + 5, 6
    LINE rx - (rdir * 9), ry + 5, rx - (rdir * 12), ry + 7, 6
    LINE rx + (rdir * 3), ry + 2, rx + (rdir * 8), ry + 4, 6
    LINE rx + (rdir * 8), ry + 4, rx + (rdir * 6), ry + 7, 6
  ELSE
    ' Ground galloping pose
    ' Far-side legs (color 8)
    LINE rx - (rdir * 4), ry + 2, rx - (rdir * 4) - leg2, ry + 7, 8
    LINE rx + (rdir * 4), ry + 2, rx + (rdir * 4) + leg1, ry + 7, 8

    ' Body and tail
    ELLIPSE rx, ry, 7, 3, 6, 6
    PSET rx - (rdir * 8), ry - 2, 15
    PSET rx - (rdir * 7), ry - 2, 7

    ' Near-side legs (color 6)
    LINE rx - (rdir * 5), ry + 2, rx - (rdir * 5) + leg1, ry + 7, 6
    LINE rx + (rdir * 3), ry + 2, rx + (rdir * 3) - leg2, ry + 7, 6
  END IF

  ' neck with red winter collar
  TRI rx + (rdir * 4), ry - 1, rx + (rdir * 7), ry - 6, rx + (rdir * 8), ry, 6, 6
  LINE rx + (rdir * 4), ry - 2, rx + (rdir * 7), ry - 1, 4

  ' head
  hx = rx + (rdir * 8)
  hy = ry - 6
  ELLIPSE hx, hy, 3, 2, 6, 6
  PSET hx + (rdir * 3), hy, 6
  PSET hx + (rdir * 3), hy - 1, 0
  PSET hx, hy - 1, 0

  ' antlers
  LINE hx - rdir, hy - 2, hx - (rdir * 3), hy - 7, 7
  LINE hx - (rdir * 2), hy - 4, hx, hy - 6, 7
  LINE hx, hy - 2, hx + rdir, hy - 7, 7
  LINE hx + rdir, hy - 5, hx + (rdir * 3), hy - 6, 7

  ' chimney smoke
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

  ' falling snowflakes
  i = 0
  WHILE i < NUM_SNOW
    PSET snx(i), sny(i), 15
    i = i + 1
  WEND

  ' greeting banner
  TEXT 100, 30, "HAPPY HOLIDAYS!", 15, 1
  TEXT 116, 42, "PRG32-BASIC", 14, 1

  ' blinking lights on the left building
  blink = INT(frame / 12) MOD 2
  lx = 52
  WHILE lx <= 118
    ' Compute Y along the two roof slopes
    IF lx <= 85 THEN
      ly = 118 - INT((lx - 48) / 2)
    ELSE
      ly = 100 + INT((lx - 85) / 2)
    END IF
    ' Alternate festive bulb colors every 6 pixels
    bidx = (INT(lx / 6) + blink) MOD 4
    bc = 14
    IF bidx = 1 THEN bc = 4
    IF bidx = 2 THEN bc = 11
    IF bidx = 3 THEN bc = 10
    CIRCLE lx, ly + 1, 1, bc, bc
    lx = lx + 6
  WEND

  ' blinking lights on the right building
  lx = 204
  WHILE lx <= 270
    IF lx <= 232 THEN
      ly = 136 - INT(((lx - 200) * 15) / 32)
    ELSE
      ly = 121 + INT(((lx - 232) * 15) / 42)
    END IF
    bidx = (INT(lx / 6) + blink) MOD 4
    bc = 14
    IF bidx = 1 THEN bc = 4
    IF bidx = 2 THEN bc = 11
    IF bidx = 3 THEN bc = 10
    CIRCLE lx, ly + 1, 1, bc, bc
    lx = lx + 6
  WEND

  time_taken = TICKS() - start
  WHILE time_taken < 80
      time_taken = TICKS() - start
  WEND
  IF display_fps THEN
    TEXT 10, 190, "Time taken: " + STR(time_taken) + " FPS: " + STR(1000/time_taken), 0, 15
  END IF

  k = INKEY
  IF k = "q" THEN keep_running = 0
  IF k = "f" THEN
    IF display_fps THEN
      display_fps = 0
    ELSE
      display_fps = 1
    END IF
  END IF
WEND
