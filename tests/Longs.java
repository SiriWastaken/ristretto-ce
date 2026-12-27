public class Longs {
    static long mix(int a, long b, int c, long d) { return a + b * c - d; }
    static long[] table(int n) {
        long[] t = new long[n];
        t[0] = 1;
        for (int i = 1; i < n; i++) t[i] = t[i - 1] * i;
        return t;
    }

    static void ops(long a, long b, int by) {
        System.out.println(a + b);
        System.out.println(a - b);
        System.out.println(a * b);
        if (b != 0) {
            System.out.println(a / b);
            System.out.println(a % b);
        }
        System.out.println(a << by);
        System.out.println(a >> by);
        System.out.println(a >>> by);
        System.out.println(a & b);
        System.out.println(a | b);
        System.out.println(a ^ b);
        System.out.println(-a);
        System.out.println(a < b);
        System.out.println(a >= b);
        System.out.println(a == b);
        System.out.println((int) a);
        System.out.println((double) a);
    }

    public static void main(String[] args) {
        long[] v = {0, 1, -1, 10, -7, 4294967295L, 4294967296L, -4294967297L, 9007199254740993L,
                    1234567890123456789L, 9223372036854775807L, -9223372036854775808L};
        for (int i = 0; i < v.length; i++) {
            for (int j = 0; j < v.length; j++) ops(v[i], v[j], i * 7 + j);
        }
        System.out.println(mix(3, 5000000000L, -2, 7L));
        long[] t = table(21);
        for (int i = 0; i < t.length; i++) System.out.println(t[i]);

        int k = 0;
        t[k++] += 41;
        long x = t[k]++;
        long y = t[k] = t[k + 1] = 99;
        System.out.println(t[0] + " " + t[1] + " " + t[2] + " " + x + " " + y);
        long total = 0;
        for (int i = 0; i < 1000; i++) total += (long) i * i * i;
        System.out.println(total);
    }
}
