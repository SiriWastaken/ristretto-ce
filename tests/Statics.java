public class Statics {
    static int count;
    static long big = 5000000000L;
    static double ratio = 0.5;
    static boolean ready;
    static final int[] SIZES = {3, 1, 2};
    static String name = "static";
    static int[][] grid = new int[3][4];

    static int after = count + SIZES.length;
    static byte small = 127;
    static char letter = 'x';
    static final double TAU = 2 * Math.PI;
    static StringBuilder log = new StringBuilder("log");

    static {
        for (int i = 0; i < 3; i++) log.append(i);
        big++;
    }

    static int depth(int n) { return n == 0 ? count : depth(n - 1); }
    static void tick() { count++; }

    public static void main(String[] args) {
        System.out.println(count + " " + big + " " + ratio + " " + ready);
        for (int i = 0; i < 1000; i++) tick();
        big += count;
        ratio *= 3;
        ready = !ready;
        grid[2][3] = SIZES[0];
        name += "!";
        System.out.println(count + " " + big + " " + ratio + " " + ready);

        for (int i = 0; i < 2000; i++) {
            int[] junk = new int[100];
            junk[0] = i;
        }
        small++;
        letter++;
        int before = count++;
        System.out.println(after + " " + small + " " + letter + " " + TAU + " " + log);
        System.out.println(before + " " + depth(50) + " " + (big = 7) + big);
        System.out.println(name + grid[2][3] + SIZES[2]);
    }
}
