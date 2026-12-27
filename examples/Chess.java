import java.util.Scanner;

/**
 * A chess engine you can play against, sized to fit Ristretto CE.
 *
 * Squares are rank * 16 + file, so a1 is 0 and h8 is 119. Any step off the board
 * then sets one of the bits in 0x88, which makes edges cheap to detect.
 *
 * Pieces are 1 to 6, positive for white and negative for black.
 *
 * A move is one int: from (7 bits), to (7), promotion (3), kind (2), and above
 * those a guess at how good it is, for sorting.
 */
public class Chess {
    static final int PAWN = 1, KNIGHT = 2, BISHOP = 3, ROOK = 4, QUEEN = 5, KING = 6;
    static final int EN_PASSANT = 1 << 17, CASTLE = 2 << 17, DOUBLE_STEP = 3 << 17;
    static final int MOVE = (1 << 19) - 1;
    static final int ORDER = 19;
    static final int MATE = 30000;
    static final int MAX_PLY = 24;
    static final int MAX_GAME = 300;
    static final int TABLE = 1024;

    static final String LETTERS = ".pnbrqk";
    static final int[] VALUES = {0, 100, 320, 330, 500, 900, 0};

    /* Knight jumps, then rook steps, then bishop steps. */
    static final int[] STEPS = {33, 31, 18, 14, -14, -18, -31, -33, 16, 1, -1, -16, 17, 15, -15, -17};
    static final int[] FIRST_STEP = {0, 0, 0, 12, 8, 8, 8};
    static final int[] LAST_STEP = {0, 0, 8, 16, 12, 16, 16};

    /* How good each square is, from white's side with rank 8 first. 5 is
     * neutral, and each step is worth 8 hundredths of a pawn. */
    static final String[] SQUARES = {
        "",
        "55555555" + "99999999" + "77788777" + "66688666" + "55588555" + "65466456" + "66633666" + "55555555",
        "02222220" + "13555531" + "25677652" + "25788752" + "25788752" + "25677652" + "13566531" + "01222210",
        "34444443" + "45555554" + "45677654" + "46677664" + "45777754" + "47777774" + "46555564" + "34344343",
        "55555555" + "67777776" + "45555554" + "45555554" + "45555554" + "45555554" + "45555554" + "55577555",
        "34455443" + "45555554" + "45666654" + "55666655" + "55666655" + "46666654" + "45655554" + "34455443",
        "21100112" + "21100112" + "21100112" + "21100112" + "32211223" + "43333334" + "66444466" + "78644687",
    };
    static final String KING_ENDGAME =
        "00122100" + "12344321" + "23677632" + "23788732" + "23788732" + "23677632" + "12355321" + "01222210";

    static final String[] BOOK = {
        "e2e4e7e5g1f3b8c6f1b5a7a6b5a4g8f6",
        "e2e4e7e5g1f3b8c6f1c4f8c5c2c3g8f6",
        "e2e4c7c5g1f3d7d6d2d4c5d4f3d4g8f6",
        "e2e4e7e6d2d4d7d5b1c3g8f6",
        "e2e4c7c6d2d4d7d5b1c3d5e4c3e4c8f5",
        "d2d4d7d5c2c4e7e6b1c3g8f6c1g5f8e7",
        "d2d4d7d5c2c4c7c6g1f3g8f6b1c3d5c4",
        "d2d4g8f6c2c4g7g6b1c3f8g7e2e4d7d6",
        "c2c4e7e5b1c3g8f6g1f3b8c6",
        "g1f3d7d5g2g3g8f6f1g2e7e6",
    };

    static int[] board = new int[128];
    static int side;
    static int castling; /* 1 and 2: white king and queen side. 4 and 8: black. */
    static int enPassant; /* the square behind a pawn that just moved two, or -1 */
    static int quietPlies; /* since the last capture or pawn move */
    static int key; /* a hash of the pieces and side to move */
    static int score; /* material and squares, positive if white is ahead */
    static boolean endgame;
    static int[] kings = new int[3]; /* by side + 1 */

    static int[] randoms = new int[13 * 64];
    static short[] worth = new short[13 * 64];
    static byte[] keepCastling = new byte[128];
    static int randomState = 610;

    /* What it takes to undo each move made so far, in the game and the search. */
    static int made;
    static int[] pastMoves = new int[MAX_GAME + 40];
    static byte[] pastCaptures = new byte[MAX_GAME + 40];
    static int[] pastStates = new int[MAX_GAME + 40];
    static int[] pastKeys = new int[MAX_GAME + 40];
    static short[] pastScores = new short[MAX_GAME + 40];

    /* Every move list in the search shares this, one after another. */
    static int[] moves = new int[1400];

    static int root; /* `made` when the search began */
    static int nodes;
    static int budget;
    static int depthNow;
    static boolean stopped;
    static int best;
    static int[] killers = new int[MAX_PLY + 1];
    static int[] tableKeys = new int[TABLE];
    static int[] tableMoves = new int[TABLE];

    static Scanner in = new Scanner(System.in);
    static int human;

    /* ---- the board ---- */

    static int index(int piece, int square) {
        return ((piece + 6) << 6) + ((square + (square & 7)) >> 1);
    }

    static int random() {
        randomState ^= randomState << 13;
        randomState ^= randomState >>> 17;
        randomState ^= randomState << 5;
        return randomState;
    }

    static void fillWorth(int piece, String squares) {
        for (int i = 0; i < 64; i++) {
            int value = VALUES[piece] + (squares.charAt(i) - '5') * 8;
            worth[((piece + 6) << 6) + (i ^ 56)] = (short) value;
            worth[((6 - piece) << 6) + i] = (short) -value;
        }
    }

    static void prepare() {
        for (int i = 0; i < randoms.length; i++) randoms[i] = random();
        for (int piece = PAWN; piece <= KING; piece++) fillWorth(piece, SQUARES[piece]);
        for (int i = 0; i < 128; i++) keepCastling[i] = 15;
        keepCastling[0] = 13;
        keepCastling[4] = 12;
        keepCastling[7] = 14;
        keepCastling[112] = 7;
        keepCastling[116] = 3;
        keepCastling[119] = 11;
    }

    static void put(int square, int piece) {
        int old = board[square];
        if (old != 0) {
            int i = index(old, square);
            key ^= randoms[i];
            score -= worth[i];
        }
        board[square] = piece;
        if (piece != 0) {
            int i = index(piece, square);
            key ^= randoms[i];
            score += worth[i];
        }
    }

    static void newGame() {
        String back = "rnbqkbnr";
        for (int i = 0; i < 128; i++) board[i] = 0;
        key = 0;
        score = 0;
        for (int file = 0; file < 8; file++) {
            int piece = LETTERS.indexOf(back.charAt(file));
            put(file, piece);
            put(16 + file, PAWN);
            put(96 + file, -PAWN);
            put(112 + file, -piece);
        }
        kings[2] = 4;
        kings[0] = 116;
        side = 1;
        castling = 15;
        enPassant = -1;
        quietPlies = 0;
        made = 0;
    }

    static boolean attacked(int square, int by) {
        int[] b = board;
        int from = square - 15 * by;
        if ((from & 0x88) == 0 && b[from] == by) return true;
        from = square - 17 * by;
        if ((from & 0x88) == 0 && b[from] == by) return true;

        int[] steps = STEPS;
        for (int i = 0; i < 8; i++) {
            from = square + steps[i];
            if ((from & 0x88) == 0 && b[from] * by == KNIGHT) return true;
        }
        for (int i = 8; i < 16; i++) {
            int step = steps[i];
            from = square + step;
            while ((from & 0x88) == 0) {
                int piece = b[from];
                if (piece != 0) {
                    piece *= by;
                    if (piece == QUEEN || piece == (i < 12 ? ROOK : BISHOP)) return true;
                    if (piece == KING && from == square + step) return true;
                    break;
                }
                from += step;
            }
        }
        return false;
    }

    static boolean inCheck() {
        return attacked(kings[side + 1], -side);
    }

    static void make(int move) {
        int from = move & 127;
        int to = move >> 7 & 127;
        int promotion = move >> 14 & 7;
        int kind = move & 3 << 17;
        int piece = board[from];

        pastMoves[made] = move;
        pastCaptures[made] = (byte) board[to];
        pastStates[made] = castling | (enPassant + 1) << 4 | quietPlies << 12;
        pastKeys[made] = key;
        pastScores[made] = (short) score;
        made++;

        quietPlies = board[to] != 0 || piece == side ? 0 : quietPlies + 1;
        put(from, 0);
        put(to, promotion != 0 ? promotion * side : piece);
        if (piece == KING * side) kings[side + 1] = to;
        if (kind == EN_PASSANT) put(to - 16 * side, 0);
        if (kind == CASTLE) {
            boolean kingSide = to > from;
            put(kingSide ? to + 1 : to - 2, 0);
            put(kingSide ? to - 1 : to + 1, ROOK * side);
        }
        enPassant = kind == DOUBLE_STEP ? to - 16 * side : -1;
        castling &= keepCastling[from] & keepCastling[to];
        side = -side;
        key = ~key;
    }

    static void unmake() {
        made--;
        int move = pastMoves[made];
        int from = move & 127;
        int to = move >> 7 & 127;
        int kind = move & 3 << 17;
        int state = pastStates[made];

        side = -side;
        int piece = (move >> 14 & 7) != 0 ? side : board[to];
        board[from] = piece;
        board[to] = pastCaptures[made];
        if (piece == KING * side) kings[side + 1] = from;
        if (kind == EN_PASSANT) board[to - 16 * side] = -side;
        if (kind == CASTLE) {
            boolean kingSide = to > from;
            board[kingSide ? to + 1 : to - 2] = ROOK * side;
            board[kingSide ? to - 1 : to + 1] = 0;
        }
        castling = state & 15;
        enPassant = (state >> 4 & 255) - 1;
        quietPlies = state >> 12;
        key = pastKeys[made];
        score = pastScores[made];
    }

    /* How many times this position came up before. */
    static int repeats() {
        int count = 0;
        int state = castling | (enPassant + 1) << 4;
        for (int i = made - 4; i >= 0 && i >= made - quietPlies; i -= 2) {
            if (pastKeys[i] == key && (pastStates[i] & 4095) == state) count++;
        }
        return count;
    }

    /* ---- finding moves ----
     * These add to `moves` starting at `at` and return where they stopped. They
     * can leave the king in check, so the caller has to test for that. */

    static int addPawnMove(int at, int from, int to, int captured, boolean quiet) {
        int move = from | to << 7;
        int order = captured == 0 ? 0 : captured * 8 + 63;

        if (to >= 16 && to < 112) {
            moves[at++] = move | order << ORDER;
            return at;
        }
        moves[at++] = move | QUEEN << 14 | order + 110 << ORDER;
        if (quiet) {
            for (int piece = KNIGHT; piece <= ROOK; piece++) moves[at++] = move | piece << 14;
        }
        return at;
    }

    static int addPawnMoves(int at, int from, boolean quiet) {
        int forward = 16 * side;
        int to = from + forward;

        if (board[to] == 0 && (quiet || to < 16 || to >= 112)) {
            at = addPawnMove(at, from, to, 0, quiet);
            boolean atStart = from >> 4 == (side == 1 ? 1 : 6);
            if (quiet && atStart && board[to + forward] == 0) {
                moves[at++] = from | to + forward << 7 | DOUBLE_STEP;
            }
        }
        for (int step = -1; step <= 1; step += 2) {
            int target = to + step;
            if ((target & 0x88) != 0) continue;
            int captured = -board[target] * side;
            if (captured > 0) {
                at = addPawnMove(at, from, target, captured, quiet);
            } else if (target == enPassant) {
                moves[at++] = from | target << 7 | EN_PASSANT | 71 << ORDER;
            }
        }
        return at;
    }

    static int addCastling(int at) {
        int king = kings[side + 1];
        int rights = side == 1 ? castling : castling >> 2;

        if ((rights & 3) == 0 || inCheck()) return at;
        if ((rights & 1) != 0 && board[king + 1] == 0 && board[king + 2] == 0
                && !attacked(king + 1, -side)) {
            moves[at++] = king | king + 2 << 7 | CASTLE | 1 << ORDER;
        }
        if ((rights & 2) != 0 && board[king - 1] == 0 && board[king - 2] == 0
                && board[king - 3] == 0 && !attacked(king - 1, -side)) {
            moves[at++] = king | king - 2 << 7 | CASTLE | 1 << ORDER;
        }
        return at;
    }

    /* Without `quiet`, only captures and promotions to a queen. */
    static int generate(int at, boolean quiet) {
        int[] b = board;
        int[] list = moves;
        int[] steps = STEPS;
        int me = side;

        for (int from = 0; from < 120; from++) {
            if ((from & 8) != 0) {
                from |= 7;
                continue;
            }
            int piece = b[from];
            if (piece == 0) continue;
            piece *= me;
            if (piece < 0) continue;
            if (piece == PAWN) {
                at = addPawnMoves(at, from, quiet);
                continue;
            }
            boolean slides = piece >= BISHOP && piece <= QUEEN;
            int last = LAST_STEP[piece];
            for (int i = FIRST_STEP[piece]; i < last; i++) {
                int step = steps[i];
                int to = from + step;
                while ((to & 0x88) == 0) {
                    int target = b[to];
                    if (target != 0) {
                        target *= me;
                        if (target < 0) {
                            list[at++] = from | to << 7 | 64 - target * 8 - piece << ORDER;
                        }
                        break;
                    }
                    if (quiet) list[at++] = from | to << 7;
                    if (!slides) break;
                    to += step;
                }
            }
        }
        return quiet ? addCastling(at) : at;
    }

    /* Fills the start of `moves` with the legal moves and returns how many. */
    static int legalMoves() {
        int end = generate(0, true);
        int count = 0;
        for (int i = 0; i < end; i++) {
            make(moves[i]);
            if (!attacked(kings[1 - side], side)) moves[count++] = moves[i];
            unmake();
        }
        return count;
    }

    /* ---- the search ---- */

    static int evaluate() {
        int value = score;
        if (endgame && (value > 250 || value < -250)) {
            /* To force mate, the winner has to bring the kings together. */
            int files = Math.abs((kings[0] & 7) - (kings[2] & 7));
            int ranks = Math.abs((kings[0] >> 4) - (kings[2] >> 4));
            int near = (14 - files - ranks) * 4;
            value += value > 0 ? near : -near;
        }
        return value * side;
    }

    static boolean outOfTime() {
        nodes++;
        /* Always finish the first depth, so there's something to play. */
        if (nodes > budget && depthNow > 1) stopped = true;
        return stopped;
    }

    /* Moves the most promising move from `at` onward to `at`. */
    static int pick(int at, int end) {
        int[] list = moves;
        int top = list[at];
        int where = at;
        for (int i = at + 1; i < end; i++) {
            if (list[i] > top) {
                top = list[i];
                where = i;
            }
        }
        list[where] = list[at];
        list[at] = top;
        return top;
    }

    /* Makes a move, unless it would leave its own king in check. */
    static boolean tryMove(int move, boolean check) {
        int king = kings[side + 1];
        int from = move & 127;
        int files = (from & 7) - (king & 7);
        int ranks = (from >> 4) - (king >> 4);
        /* Only a piece in line with its king can have been shielding it. */
        boolean inLine = files == 0 || ranks == 0 || files == ranks || files == -ranks;

        make(move);
        if ((check || inLine || (move & 3 << 17) == EN_PASSANT) && attacked(kings[1 - side], side)) {
            unmake();
            return false;
        }
        return true;
    }

    /* Follows captures until things settle, so a search never stops halfway
     * through a trade. */
    static int settle(int at, int alpha, int beta) {
        if (outOfTime()) return 0;
        int stand = evaluate();
        if (stand >= beta || at > 1150 || made - root >= depthNow + 6) return stand;
        if (stand > alpha) alpha = stand;

        int end = generate(at, false);
        for (int i = at; i < end; i++) {
            int move = pick(i, end);
            int captured = Math.abs(board[move >> 7 & 127]);
            /* Skip captures that couldn't catch up even if they were free. */
            if ((move >> 14 & 7) == 0 && stand + VALUES[captured] + 200 <= alpha) continue;
            if (!tryMove(move, false)) continue;
            int value = -settle(end, -beta, -alpha);
            unmake();
            if (stopped) return 0;
            if (value >= beta) return value;
            if (value > alpha) alpha = value;
        }
        return alpha;
    }

    /* Alpha-beta: alpha is what we already have, and beta is the most the
     * opponent will allow. */
    static int search(int at, int depth, int alpha, int beta) {
        int ply = made - root;
        if (ply > 0 && (quietPlies >= 100 || repeats() > 0)) return 0;

        boolean check = inCheck();
        if (check) depth++;
        if (depth <= 0 || ply >= MAX_PLY || at > 1150) return settle(at, alpha, beta);
        if (outOfTime()) return 0;

        int end = generate(at, true);
        int slot = key & TABLE - 1;
        int remembered = tableKeys[slot] == key ? tableMoves[slot] : 0;
        int killer = killers[ply];
        for (int i = at; i < end; i++) {
            int move = moves[i];
            if (move == killer) moves[i] = move | 60 << ORDER;
            if ((move & MOVE) == remembered) moves[i] = move & MOVE | 4000 << ORDER;
        }

        int bestValue = -MATE;
        int bestMove = 0;
        boolean sorted = false;
        for (int i = at; i < end; i++) {
            int move = sorted ? moves[i] : pick(i, end);
            if (move <= MOVE) sorted = true;
            if (!tryMove(move, check)) continue;
            int value = -search(end, depth - 1, -beta, -alpha);
            unmake();
            if (stopped) return 0;
            if (value > bestValue) {
                bestValue = value;
                bestMove = move & MOVE;
                if (ply == 0) best = bestMove;
                if (value > alpha) alpha = value;
                if (alpha >= beta) {
                    if (move <= MOVE) killers[ply] = move;
                    break;
                }
            }
        }
        if (bestMove == 0) return check ? ply - MATE : 0;
        tableKeys[slot] = key;
        tableMoves[slot] = bestMove;
        return bestValue;
    }

    /* Searches one move deeper each time until the budget runs out. */
    static int think() {
        int pieces = 0;
        for (int i = 0; i < 120; i++) {
            int piece = Math.abs(board[i]);
            if (piece > PAWN && piece < KING) pieces += VALUES[piece];
        }
        endgame = pieces < 2700;
        fillWorth(KING, endgame ? KING_ENDGAME : SQUARES[KING]);
        score = 0;
        for (int i = 0; i < 120; i++) {
            if (board[i] != 0) score += worth[index(board[i], i)];
        }

        root = made;
        nodes = 0;
        stopped = false;
        for (int i = 0; i <= MAX_PLY; i++) killers[i] = 0;
        for (depthNow = 1; depthNow <= 12 && !stopped; depthNow++) {
            System.out.print(".");
            int value = search(0, depthNow, -MATE, MATE);
            if (value > MATE - 100 || value < 100 - MATE) break;
        }
        return best;
    }

    /* ---- playing ---- */

    static String squareName(int square) {
        return "" + (char) ('a' + (square & 7)) + (char) ('1' + (square >> 4));
    }

    static String moveName(int move) {
        String name = squareName(move & 127) + squareName(move >> 7 & 127);
        int promotion = move >> 14 & 7;
        return promotion == 0 ? name : name + LETTERS.charAt(promotion);
    }

    /* Returns 0 if it isn't a legal move. A promotion is to a queen by default. */
    static int findMove(String name) {
        int count = legalMoves();
        for (int i = 0; i < count; i++) {
            String legal = moveName(moves[i]);
            if (legal.equals(name) || legal.equals(name + "q")) return moves[i] & MOVE;
        }
        return 0;
    }

    static int bookMove() {
        String game = "";
        for (int i = 0; i < made; i++) game += moveName(pastMoves[i]);

        int skip = (int) (Math.random() * BOOK.length);
        for (int i = 0; i < BOOK.length; i++) {
            String line = BOOK[(i + skip) % BOOK.length];
            if (line.length() > game.length() && line.indexOf(game) == 0) {
                return findMove(line.substring(game.length(), game.length() + 4));
            }
        }
        return 0;
    }

    static String sideNote(int row) {
        switch (row) {
            case 0: return "Move";
            case 1: return " " + (made / 2 + 1);
            case 3: return made > 1 ? moveName(pastMoves[made - 2]) : "";
            case 4: return made > 0 ? moveName(pastMoves[made - 1]) : "";
            case 6: return inCheck() ? "Check!" : "";
            default: return "";
        }
    }

    static void draw() {
        System.out.println();
        for (int row = 0; row < 8; row++) {
            int rank = human == 1 ? 7 - row : row;
            StringBuilder line = new StringBuilder();
            line.append(rank + 1);
            for (int column = 0; column < 8; column++) {
                int file = human == 1 ? column : 7 - column;
                int piece = board[rank * 16 + file];
                char letter = LETTERS.charAt(Math.abs(piece));
                line.append(' ').append(piece > 0 ? Character.toUpperCase(letter) : letter);
            }
            System.out.println(line.append("  ").append(sideNote(row)));
        }
        System.out.println(human == 1 ? "  a b c d e f g h" : "  h g f e d c b a");
    }

    static boolean bareKings() {
        int minors = 0;
        for (int i = 0; i < 120; i++) {
            int piece = Math.abs(board[i]);
            if (piece == PAWN || piece == ROOK || piece == QUEEN) return false;
            if (piece == KNIGHT || piece == BISHOP) minors++;
        }
        return minors < 2;
    }

    /* Returns why the game is over, or null if it isn't. */
    static String result() {
        if (legalMoves() == 0) {
            if (!inCheck()) return "Draw: stalemate";
            return side == human ? "Checkmate. I win!" : "Checkmate. You win!";
        }
        if (repeats() >= 2) return "Draw: repetition";
        if (quietPlies >= 100) return "Draw: 50 moves";
        if (bareKings()) return "Draw: bare kings";
        if (made >= MAX_GAME) return "Draw: too long";
        return null;
    }

    /* Returns false if the player gives up. */
    static boolean humanTurn() {
        while (true) {
            System.out.print("> ");
            String text = in.nextLine().trim().toLowerCase();
            if (text.equals("q")) return false;
            if (text.equals("u") && made >= 2) {
                unmake();
                unmake();
                draw();
            } else if (text.equals("h")) {
                System.out.println(moveName(think()));
            } else {
                int move = findMove(text);
                if (move != 0) {
                    make(move);
                    return true;
                }
                System.out.println("e2e4, u, h or q");
            }
        }
    }

    static void computerTurn() {
        int move = bookMove();
        make(move != 0 ? move : think());
    }

    static void play() {
        newGame();
        System.out.print("Level 1-5? ");
        String level = in.nextLine().trim();
        int power = level.length() == 1 && Character.isDigit(level.charAt(0)) ? level.charAt(0) - '0' : 1;
        budget = 25 << Math.max(1, Math.min(power, 5));
        System.out.print("Play white? ");
        human = in.nextLine().trim().toLowerCase().equals("n") ? -1 : 1;

        String end = null;
        while (end == null) {
            if (side == human) {
                draw();
                if (!humanTurn()) return;
            } else {
                computerTurn();
            }
            end = result();
        }
        draw();
        System.out.println(end);
    }

    public static void main(String[] args) {
        prepare();
        System.out.println("Ristretto Chess");
        do {
            play();
            System.out.print("Again? ");
        } while (in.nextLine().trim().toLowerCase().equals("y"));
    }
}
