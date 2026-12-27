public class Garbage {
    static int[][] build(int n) {
        int[][] t = new int[n][n];
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) t[i][j] = i * j;
        return t;
    }

    public static void main(String[] args) {
        int[] keep = {1, 2, 3};
        String[] names = new String[20];
        Object[] self = new Object[2];
        self[0] = self;
        self[1] = keep;
        StringBuilder log = new StringBuilder();

        for (int i = 0; i < 3000; i++) {
            names[i % 20] = "name " + i;
            int[] junk = new int[i % 200];
            for (int j = 0; j < junk.length; j++) junk[j] = j;
            if (i % 50 == 0) log.append(i).append(',');
            if (i % 97 == 0) {
                int[][] t = build(20);
                System.out.println(t[19][19] + t[7][3]);
            }
        }
        for (int i = 0; i < 20; i++) System.out.println(names[i]);
        System.out.println(keep[0] + keep[1] + keep[2]);
        System.out.println(self[1] == keep && self[0] == self);
        System.out.println(log);

        String s = "";
        for (int i = 0; i < 1000; i++) s += (char) ('a' + i % 26);
        System.out.println(s);
    }
}
