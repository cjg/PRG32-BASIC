' PRG32-BASIC TIMES SQUARE INSPIRED NEW YEAR 2027
' Demonstrates: 1D arrays (DIM), real-time timing (TICKS),
' trigonometry (SIN/COS in degrees), graphics primitives,
' keyboard input (INKEY), and modular FUNCTIONs with SHARED state.

' --- Global Constants & Particle Arrays ---
' Starfield coordinates (x, y)
NUM_STARS = 24
DIM star_x(24)
DIM star_y(24)

' Firework rockets (position, target height, color, 0=rising / 1=burst)
NUM_ROCKETS = 3
NUM_SPARKS = 16
DIM rocket_x(3)
DIM rocket_y(3)
DIM rocket_target_y(3)
DIM rocket_color(3)
DIM rocket_burst(3)

' Firework sparks (NUM_ROCKETS * NUM_SPARKS = 48 flattened into 1D arrays)
DIM spark_x(48)
DIM spark_y(48)
DIM spark_vx(48)
DIM spark_vy(48)
DIM spark_age(48)

' Confetti particles
NUM_CONFETTI = 30
DIM confetti_x(30)
DIM confetti_y(30)
DIM confetti_color(30)

' --- Main Program State ---
frame = 0
keep_running = 1
show_fps = 0
start_ms = TICKS()
secs_left = 10

InitScene()

' --- Main Animation Loop ---
WHILE keep_running
    frame_start_ms = TICKS()
    frame = frame + 1

    ' Compute real-time 10-second countdown using TICKS() (milliseconds)
    elapsed_secs = INT((frame_start_ms - start_ms) / 1000)
    secs_left = 10 - elapsed_secs
    IF secs_left < 0 THEN secs_left = 0

    ' Drop the ball smoothly from y=28 to y=84 over 10,000 ms
    ball_y = 28
    IF secs_left > 0 THEN
        ball_y = 28 + INT(((frame_start_ms - start_ms) * 56) / 10000)
    ELSE
        ball_y = 84
        UpdateFireworks()
        UpdateConfetti()
    END IF
    IF ball_y > 84 THEN ball_y = 84

    ' Draw scene back-to-front (painter's algorithm)
    DrawSky()
    IF secs_left = 0 THEN DrawFireworks()
    DrawBuildings(secs_left)
    DrawTower(secs_left, ball_y)
    DrawCrowd(secs_left)
    DrawBanner(secs_left)

    ' Optional frame-time / FPS readout
    IF show_fps = 1 THEN
        frame_time_ms = TICKS() - frame_start_ms
        IF frame_time_ms < 1 THEN frame_time_ms = 1
        TEXT 4, 190, "FPS:" + STR(INT(1000 / frame_time_ms)), 15, 0
    END IF

    ' Non-blocking keyboard controls
    key_pressed = INKEY
    IF key_pressed = "q" OR key_pressed = "Q" THEN keep_running = 0
    IF key_pressed = "r" OR key_pressed = "R" THEN start_ms = TICKS()
    IF key_pressed = "f" OR key_pressed = "F" THEN show_fps = 1 - show_fps
WEND

' --- Functions (defined at the bottom; globals require SHARED) ---

' Populate initial random positions for stars, rockets, and confetti
FUNCTION InitScene()
    SHARED NUM_STARS, star_x, star_y
    SHARED NUM_ROCKETS, rocket_x, rocket_y, rocket_target_y, rocket_color, rocket_burst
    SHARED NUM_CONFETTI, confetti_x, confetti_y, confetti_color

    idx = 0
    WHILE idx < NUM_STARS
        star_x(idx) = INT(RND() * 320)
        star_y(idx) = INT(RND() * 105)
        idx = idx + 1
    WEND

    idx = 0
    WHILE idx < NUM_ROCKETS
        rocket_x(idx) = 45 + idx * 115
        rocket_y(idx) = 160
        rocket_target_y(idx) = 25 + INT(RND() * 40)
        rocket_color(idx) = 11 + idx
        IF rocket_color(idx) > 14 THEN rocket_color(idx) = 14
        rocket_burst(idx) = 0
        idx = idx + 1
    WEND

    idx = 0
    WHILE idx < NUM_CONFETTI
        confetti_x(idx) = INT(RND() * 320)
        confetti_y(idx) = INT(RND() * 200)
        confetti_color(idx) = 10 + (idx MOD 5)
        idx = idx + 1
    WEND
END FUNCTION

' Advance rising rockets and burst sparks using radial velocity + gravity
FUNCTION UpdateFireworks()
    SHARED NUM_ROCKETS, NUM_SPARKS, rocket_x, rocket_y, rocket_target_y, rocket_color, rocket_burst
    SHARED spark_x, spark_y, spark_vx, spark_vy, spark_age

    rocket_idx = 0
    WHILE rocket_idx < NUM_ROCKETS
        IF rocket_burst(rocket_idx) = 0 THEN
            rocket_y(rocket_idx) = rocket_y(rocket_idx) - 4
            IF rocket_y(rocket_idx) <= rocket_target_y(rocket_idx) THEN
                rocket_burst(rocket_idx) = 1
                spark_idx = 0
                WHILE spark_idx < NUM_SPARKS
                    slot = rocket_idx * NUM_SPARKS + spark_idx
                    angle_deg = spark_idx * (360 / NUM_SPARKS) + INT(RND() * 12)
                    speed = 1.2 + RND() * 2.0
                    spark_x(slot) = rocket_x(rocket_idx)
                    spark_y(slot) = rocket_y(rocket_idx)
                    spark_vx(slot) = COS(angle_deg) * speed
                    spark_vy(slot) = SIN(angle_deg) * speed
                    spark_age(slot) = 0
                    spark_idx = spark_idx + 1
                WEND
            END IF
        ELSE
            any_alive = 0
            spark_idx = 0
            WHILE spark_idx < NUM_SPARKS
                slot = rocket_idx * NUM_SPARKS + spark_idx
                IF spark_age(slot) < 28 THEN
                    spark_x(slot) = spark_x(slot) + spark_vx(slot)
                    spark_y(slot) = spark_y(slot) + spark_vy(slot)
                    spark_vy(slot) = spark_vy(slot) + 0.12
                    spark_age(slot) = spark_age(slot) + 1
                    any_alive = 1
                END IF
                spark_idx = spark_idx + 1
            WEND
            IF any_alive = 0 THEN
                rocket_x(rocket_idx) = 35 + INT(RND() * 250)
                rocket_y(rocket_idx) = 160
                rocket_target_y(rocket_idx) = 24 + INT(RND() * 45)
                rocket_color(rocket_idx) = 10 + INT(RND() * 5)
                rocket_burst(rocket_idx) = 0
            END IF
        END IF
        rocket_idx = rocket_idx + 1
    WEND
END FUNCTION

' Drift confetti downward with a sinusoidal horizontal sway
FUNCTION UpdateConfetti()
    SHARED NUM_CONFETTI, confetti_x, confetti_y, frame

    idx = 0
    WHILE idx < NUM_CONFETTI
        confetti_y(idx) = confetti_y(idx) + 1 + (idx MOD 2)
        confetti_x(idx) = confetti_x(idx) + SIN(frame * 4 + idx * 25)
        IF confetti_y(idx) >= 200 THEN
            confetti_y(idx) = 0
            confetti_x(idx) = INT(RND() * 320)
        END IF
        idx = idx + 1
    WEND
END FUNCTION

' Clear the screen to dark blue (1) and twinkle stars using MOD
FUNCTION DrawSky()
    SHARED NUM_STARS, star_x, star_y, frame

    CLS 1
    idx = 0
    WHILE idx < NUM_STARS
        star_color = 15
        IF (frame + idx * 5) MOD 18 < 6 THEN star_color = 7
        PSET star_x(idx), star_y(idx), star_color
        idx = idx + 1
    WEND
END FUNCTION

' Draw rising rocket trails or fading burst sparks
FUNCTION DrawFireworks()
    SHARED NUM_ROCKETS, NUM_SPARKS, rocket_x, rocket_y, rocket_color, rocket_burst
    SHARED spark_x, spark_y, spark_age

    rocket_idx = 0
    WHILE rocket_idx < NUM_ROCKETS
        IF rocket_burst(rocket_idx) = 0 THEN
            LINE rocket_x(rocket_idx), rocket_y(rocket_idx), rocket_x(rocket_idx), rocket_y(rocket_idx) + 6, 14
            PSET rocket_x(rocket_idx), rocket_y(rocket_idx), 15
        ELSE
            spark_idx = 0
            WHILE spark_idx < NUM_SPARKS
                slot = rocket_idx * NUM_SPARKS + spark_idx
                age = spark_age(slot)
                IF age < 28 THEN
                    spark_color = rocket_color(rocket_idx)
                    IF age < 5 THEN spark_color = 15
                    IF age > 18 THEN spark_color = 8
                    PSET INT(spark_x(slot)), INT(spark_y(slot)), spark_color
                END IF
                spark_idx = spark_idx + 1
            WEND
        END IF
        rocket_idx = rocket_idx + 1
    WEND
END FUNCTION

' Draw colorful buildings and cycle neon sign colors with frame / N MOD 2
FUNCTION DrawBuildings(secs_remaining)
    SHARED frame

    RECT 0, 128, 44, 72, 11, 3
    RECT 46, 108, 46, 92, 13, 5
    RECT 94, 136, 40, 64, 12, 4
    RECT 186, 132, 42, 68, 10, 2
    RECT 230, 104, 46, 96, 11, 9
    RECT 278, 124, 42, 76, 14, 6

    sign_color_a = 12
    IF (frame / 10) MOD 2 = 0 THEN sign_color_a = 13
    sign_color_b = 9
    IF (frame / 8) MOD 2 = 0 THEN sign_color_b = 3
    sign_color_c = 5
    IF (frame / 12) MOD 2 = 0 THEN sign_color_c = 1

    RECT 8, 138, 10, 10, 14, 14
    RECT 24, 138, 10, 10, 15, 15
    RECT 8, 156, 28, 16, 14, sign_color_a
    TEXT 11, 160, "PRG", 15, sign_color_a

    RECT 54, 118, 10, 10, 14, 14
    RECT 72, 118, 10, 10, 11, 11
    RECT 52, 136, 34, 16, 11, sign_color_b
    IF secs_remaining = 0 AND (frame / 12) MOD 2 = 0 THEN
        TEXT 54, 140, "2027", 14, sign_color_b
    ELSE
        TEXT 54, 140, "LIVE", 14, sign_color_b
    END IF
    RECT 54, 160, 10, 12, 14, 14
    RECT 72, 160, 10, 12, 14, 14

    RECT 102, 146, 10, 10, 14, 14
    RECT 118, 146, 10, 10, 14, 14
    RECT 102, 164, 24, 12, 15, sign_color_a

    RECT 194, 142, 10, 10, 14, 14
    RECT 210, 142, 10, 10, 11, 11
    RECT 194, 162, 26, 14, 14, sign_color_b

    RECT 238, 114, 10, 10, 14, 14
    RECT 256, 114, 10, 10, 15, 15
    RECT 236, 134, 34, 16, 14, sign_color_c
    IF secs_remaining = 0 AND (frame / 10) MOD 2 = 0 THEN
        TEXT 238, 138, "HNY!", 14, sign_color_c
    ELSE
        TEXT 238, 138, "2027", 15, sign_color_c
    END IF
    RECT 238, 160, 10, 12, 14, 14
    RECT 256, 160, 10, 12, 14, 14

    RECT 286, 134, 10, 10, 15, 15
    RECT 302, 134, 10, 10, 14, 14
    RECT 286, 154, 26, 16, sign_color_a, 14
END FUNCTION

' Draw the central tower, countdown marquee, and sparkling dropping ball
FUNCTION DrawTower(secs_remaining, drop_ball_y)
    SHARED frame

    LINE 160, 22, 160, 94, 7
    RECT 138, 94, 44, 106, 15, 8
    RECT 142, 102, 36, 18, 14, 1
    IF secs_remaining = 0 THEN
        TEXT 144, 107, "2027", 14, 1
    ELSE
        IF secs_remaining < 10 THEN
            TEXT 156, 107, STR(secs_remaining), 15, 1
        ELSE
            TEXT 152, 107, "10", 15, 1
        END IF
    END IF
    RECT 146, 130, 10, 14, 11, 11
    RECT 164, 130, 10, 14, 11, 11
    RECT 146, 154, 10, 14, 14, 14
    RECT 164, 154, 10, 14, 14, 14

    ball_color = 14
    IF (frame MOD 6) < 2 THEN ball_color = 15
    IF (frame MOD 6) >= 4 THEN ball_color = 11
    CIRCLE 160, drop_ball_y, 8, 15, ball_color
    PSET 157, drop_ball_y - 3, 15
    PSET 163, drop_ball_y + 2, 12
END FUNCTION

' Draw crowd silhouettes; jump and raise arms using SIN() once secs_remaining = 0
FUNCTION DrawCrowd(secs_remaining)
    SHARED frame

    person_x = 6
    idx = 0
    WHILE person_x < 316
        jump_offset = 0
        IF secs_remaining = 0 THEN
            jump_offset = ABS(INT(SIN(frame * 16 + idx * 47) * 5))
        END IF
        person_y = 191 - jump_offset
        person_color = 10 + (idx MOD 6)
        CIRCLE person_x, person_y, 3, 0, person_color
        RECT person_x - 4, person_y + 3, 8, 9, 0, person_color
        IF secs_remaining = 0 AND (idx MOD 2 = 0) THEN
            LINE person_x - 4, person_y + 4, person_x - 6, person_y - 2, person_color
            LINE person_x + 4, person_y + 4, person_x + 6, person_y - 2, person_color
        END IF
        person_x = person_x + 12
        idx = idx + 1
    WEND
END FUNCTION

' Draw falling confetti and pulsing New Year banner at midnight
FUNCTION DrawBanner(secs_remaining)
    SHARED NUM_CONFETTI, confetti_x, confetti_y, confetti_color, frame

    IF secs_remaining = 0 THEN
        idx = 0
        WHILE idx < NUM_CONFETTI
            PSET INT(confetti_x(idx)), INT(confetti_y(idx)), confetti_color(idx)
            idx = idx + 1
        WEND
        banner_color = 14
        IF (frame / 6) MOD 2 = 0 THEN banner_color = 12
        RECT 56, 4, 208, 18, banner_color
        TEXT 78, 9, "HAPPY NEW YEAR 2027!", 15, 1
    END IF
END FUNCTION
