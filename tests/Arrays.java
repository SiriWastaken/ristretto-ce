public class Arrays {
    static int[][] multiply(int[][] a, int[][] b) {
        int[][] c = new int[a.length][b[0].length];
        for (int i = 0; i < a.length; i++)
            for (int j = 0; j < b[0].length; j++)
                for (int k = 0; k < b.length; k++) c[i][j] += a[i][k] * b[k][j];
        return c;
    }

    static int classify(int n) {
        switch (n) {
            case 0: return 10;
            case 1:
            case 2: n += 5;
            case 3: return n;
            case -4: return 44;
            default: return -1;
        }
    }

    static String sparse(int n) {
        switch (n) {
            case -100000: return "low";
            case 7: return "seven";
            case 2000000000: return "high";
        }
        return "other";
    }

    public static void main(String[] args) {
        int[][] m = multiply(new int[][] {{1, 2}, {3, 4}, {5, 6}}, new int[][] {{7, 8, 9}, {10, 11, 12}});
        for (int[] row : m) {
            for (int x : row) System.out.print(x + " ");
            System.out.println();
        }
        long[][][] deep = new long[2][3][4];
        deep[1][2][3] = 1L << 40;
        deep[1][2][3]++;
        System.out.println(deep[1][2][3] + deep[0][0][0]);
        int[][] ragged = new int[4][];
        for (int i = 0; i < 4; i++) ragged[i] = new int[i];
        System.out.println(ragged[3].length + ragged[0].length);
        String[][] board = new String[2][2];
        board[1][0] = "X";
        System.out.println(board[1][0] + board[0][1]);

        byte[] b = {127, -128, 5};
        b[0]++;
        b[2] = (byte) 200;
        short[] s = {32767, 1};
        s[0]++;
        char[] c = {'a', 65535};
        c[1]++;
        boolean[][] f = new boolean[2][2];
        f[1][1] = true;
        System.out.println(b[0] + " " + b[1] + " " + b[2] + " " + s[0] + " " + s[1] + " " + (int) c[1] + f[1][1] + f[0][1]);
        int[] copy = m[0].clone();
        copy[0] = -1;
        System.out.println(m[0][0] + " " + copy[0] + " " + copy[2]);

        for (int i = -5; i < 6; i++) System.out.print(classify(i) + " ");
        System.out.println();
        System.out.println(sparse(-100000) + sparse(7) + sparse(2000000000) + sparse(8));
        int count = 0;
        for (int i = 0; i < 1000; i++) {
            switch (i % 3) {
                case 0: continue;
                case 1: count++; break;
                default: count += 2;
            }
        }
        System.out.println(count);
        System.out.println(Math.max(3, -4) + Math.min(3, -4) + Math.abs(-9) + Math.max(1L, 2L) + Math.abs(-3L));
        int big = 5;
        big += 30000;
        System.out.println(big);
    }
}
