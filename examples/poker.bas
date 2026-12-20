' Ranks labels
DIM ranks(13)
ranks(0) = "A"
ranks(1) = "2"
ranks(2) = "3"
ranks(3) = "4"
ranks(4) = "5"
ranks(5) = "6"
ranks(6) = "7"
ranks(7) = "8"
ranks(8) = "9"
ranks(9) = "10"
ranks(10) = "J"
ranks(11) = "Q"
ranks(12) = "K"

DIM rank_cnt(13)

' Four distinct palette colors for the 4 suits
DIM suit_col(4)
suit_col(0) = 12
suit_col(1) = 14
suit_col(2) = 10
suit_col(3) = 1

' Initialize the deck
DIM deck(52)
i = 0
WHILE i < 52
    deck(i) = i
    i = i + 1
END WHILE

DIM hand(5)
DIM held(5)

' State of the game
'  0 -> betting

state = 0
credits = 100
bet = 1
running = 1

msg = "SET BET & DEAL"

' Main loop
WHILE running
    ' render the screen
    CLS
    TEXT 10, 10, "CREDITS: " + STR(credits), 1500
    TEXT 180, 10, "BET: " + STR(bet), 1400
    TEXT 10, 30, msg, 1100

    i = 0
    WHILE state > 0 AND i < 5
        suit = INT(hand(i) / 13)
        rank = hand(i) MOD 13
        cx = 10+26+i*62
        cy = 160
        CIRCLE cx, cy, 26, suit_col(suit), suit_col(suit)
        CIRCLE cx, cy, 14, 15, 15
        off = 0
        IF rank = 9 THEN
            off = 4
        END IF
        TEXT cx - 4 - off, cy - 4, ranks(rank), 0, 15

        IF held(i) THEN
            TEXT cx - 16, 190, "HOLD", 15
        END IF

        i = i + 1
    END WHILE

    btn = INKEY
    WHILE btn = ""
        btn = INKEY
    END WHILE

    ' exit with x or q buttons
    running = btn <> "x" AND btn <> "q"

    ' betting state, before dealing the cards
    IF state = 0 THEN
        msg = "SET BET & DEAL"
        IF btn = "+" OR btn = "=" THEN
            bet = bet + 1
        END IF
        IF btn = "-" OR btn = "_" THEN
            bet = bet - 1
        END IF
        IF bet <= 0 THEN
            bet = 1
        END IF
        IF bet > credits THEN
            bet = credits
        END IF

        IF btn = " " THEN
            ' deal the cards
            state = 1
        END IF
    END IF

    ' shuffle and initial deal
    IF state = 1 THEN
        ' shuffle the cards
        i = 0
        WHILE i < 52
            deck(i) = i
            i = i + 1
        END WHILE

        i = 51
        WHILE i > 0
            j = INT(RND() * (i + 1))
            tmp = deck(i)
            deck(i) = deck(j)
            deck(j) = tmp
            i = i - 1
        END WHILE

        i = 0
        WHILE i < 5
            hand(i) = deck(i)
            held(i) = 0
            i = i + 1
        END WHILE

        deck_pos = 5

        state = 2
        credits = credits - bet
        btn = ""
    END IF

    ' choose cards to hold
    IF state = 2 THEN
        msg = "CHOOSE CARDS TO HOLD"
        IF btn <> "" THEN
            i = ASC(btn) - ASC("1")
            IF i >= 0 AND i < 5 THEN
                IF held(i) THEN
                    held(i) = 0
                ELSE
                    held(i) = 1
                END IF
            END IF
        END IF
        IF btn = " " THEN
            state = 3
            btn = ""
        END IF
    END IF

    ' redeal unheld cards
    IF state = 3 THEN
        i = 0
        WHILE i < 5
            IF held(i) = 0 THEN
                hand(i) = deck(deck_pos)
                deck_pos = deck_pos + 1
            END IF
            i = i + 1
        END WHILE

        ' we count how many of each rank we have
        i = 0
        WHILE i < 13
            rank_cnt(i) = 0
            i = i + 1
        END WHILE

        i = 0
        WHILE i < 5
            r = hand(i) MOD 13
            rank_cnt(r) = rank_cnt(r) + 1
            i = i + 1
        END WHILE

        ' we check if all the cards are of the same suit
        suit = INT(hand(0) / 13)
        flush = 1
        i = 1
        WHILE i < 5
            IF INT(hand(i) / 13) <> suit THEN
                flush = 0
            END IF
            i = i + 1
        END WHILE

        pairs = 0
        high_pair = 0
        trips = 0
        quads = 0
        min_r = 99
        max_r = -1

        r = 0
        WHILE r < 13
            cnt = rank_cnt(r)
            IF cnt = 2 THEN
                pairs = pairs + 1
                IF r = 0 OR r >= 10 THEN
                    high_pair = 1
                END IF
            END IF
            IF cnt = 3 THEN
                trips = 1
            END IF
            IF cnt = 4 THEN
                quads = 1
            END IF
            IF cnt > 0 THEN
                IF r < min_r THEN
                    min_r = r
                END IF
                IF r > max_r THEN
                    max_r = r
                END IF
            END IF
            r = r + 1
        END WHILE

        straight = 0
        royal = 0
        IF pairs = 0 AND trips = 0 AND quads = 0 THEN
            IF (max_r - min_r) = 4 THEN
                straight = 1
            END IF
            IF rank_cnt(0) = 1 AND rank_cnt(9) = 1 AND rank_cnt(10) = 1 AND rank_cnt(11) = 1 AND rank_cnt(12) = 1 THEN
                straight = 1
                royal = 1
            END IF
        END IF

        mult = 0
        msg = "NO WIN"
        IF straight = 1 AND flush = 1 AND royal = 1 THEN
            mult = 250
            msg = "ROYAL FLUSH!"
        ELSE IF straight = 1 AND flush = 1 THEN
            mult = 50
            msg = "STRAIGHT FLUSH!"
        ELSE IF quads = 1 THEN
            mult = 25
            msg = "FOUR OF A KIND!"
        ELSE IF trips = 1 AND pairs = 1 THEN
            mult = 9
            msg = "FULL HOUSE!"
        ELSE IF flush = 1 THEN
            mult = 6
            msg = "FLUSH!"
        ELSE IF straight = 1 THEN
            mult = 4
            msg = "STRAIGHT!"
        ELSE IF trips = 1 THEN
            mult = 3
            msg = "THREE OF A KIND!"
        ELSE IF pairs = 2 THEN
            mult = 2
            msg = "TWO PAIR!"
        ELSE IF high_pair = 1 THEN
            mult = 1
            msg = "JACKS OR BETTER!"
        END IF

        win = mult * bet
        credits = credits + win
        state = 4
        btn = ""
    END IF

    ' show result and wait for next hand
    IF state = 4 THEN
        IF btn <> "" THEN
            msg = "SET BET & DEAL"
            state = 0
        END IF
    END IF
END WHILE
