public class Flow {
    static boolean even(int n) { return n == 0 || odd(n - 1); }
    static boolean odd(int n) { return n != 0 && even(n - 1); }
    static int over(int n) { return n; }
    static int over(int[] a) { return a.length; }
    static int three(int a, int[] b, String s, int c) {
        System.out.println(s);
        return a * 100 + b[0] * 10 + c;
    }
    static String pick(boolean b) { return b ? "yes" : null; }
    static int[] make(int n) {
        int[] a = new int[n];
        for (int i = 0; i < n; i++) a[i] = i * i;
        return a;
    }

    public static void main(String[] args) {
        System.out.println(args.length);
        System.out.println(even(100));
        System.out.println(over(9));
        System.out.println(over(new int[4]));
        System.out.println(three(1, new int[] {2}, "hi", 3));
        System.out.println(pick(true));
        System.out.println(pick(false));

        int[] a = make(6);
        int i = 0;
        a[i++] += 5;
        a[i++]++;
        int x = a[i++]--;
        int y = ++a[i];
        int z = a[0] = 77;
        for (int k = 0; k < a.length; k++) System.out.println(a[k]);
        System.out.println(x);
        System.out.println(y);
        System.out.println(z);

        int total = 0;
        outer:
        for (int r = 0; r < 10; r++) {
            for (int c = 0; c < 10; c++) {
                if (c == 7) continue outer;
                if (r == 8) break outer;
                total += c;
            }
        }
        System.out.println(total);
        do { total -= 300; } while (total > -1000);
        total += 1000;
        System.out.println(total);

        int[] none = null;
        System.out.println(none == null);
        System.out.println(a != none);
        boolean[] flags = new boolean[3];
        flags[1] = !flags[0];
        System.out.println(flags[1]);
        System.out.println('J');
        System.out.print("a");
        System.out.print('b');
        System.out.println("");

        int steps = 0;
        while (steps < 100000) steps++;
        System.out.println(steps);
    }
}
