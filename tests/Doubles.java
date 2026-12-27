public class Doubles {
    static double half(int n, double x, long m) { return (n * x + m) / 2; }

    static void show(double d) {
        System.out.println(d);
        System.out.println(-d);
        System.out.println((int) d);
        System.out.println((long) d);
        System.out.println(Math.round(d));
        System.out.println(Math.floor(d));
        System.out.println(Math.ceil(d));
        System.out.println(Math.abs(d));
        System.out.println(Math.sqrt(d));
        System.out.println(d % 0.7);
        System.out.println(-d % 0.7);
    }

    static void compare(double a, double b) {
        System.out.println((a < b) + " " + (a <= b) + " " + (a > b) + " " + (a >= b) + " "
                + (a == b) + " " + (a != b));
        System.out.println(Math.max(a, b) + " " + Math.min(a, b));
        System.out.println(a + b);
        System.out.println(a - b);
        System.out.println(a * b);
        System.out.println(a / b);
    }

    public static void main(String[] args) {
        double zero = args.length;
        double[] v = {0, 1, 0.1, 0.5, 1.5, 2.5, 3.14159, 100, 1234567, 9999999, 10000000,
                      123456789.125, 0.001, 0.00099, 1e-5, 1e10, 1e21, 1e22, 1e23, 1e100, 1e300,
                      1.7976931348623157e308, 4.9e-324, 2.2250738585072014e-308, 2e-323,
                      0.49999999999999994, 4503599627370497.5, 9007199254740992.0,
                      1 / zero, -1 / zero, zero / zero, 2147483647.5, 9.3e18, 1.0 / 3, 2.0 / 3};
        for (int i = 0; i < v.length; i++) {
            show(v[i]);
            for (int j = 0; j < v.length; j += 3) compare(v[i], v[j]);
        }

        double d = 1;
        for (int i = 0; i < 640; i++) {
            d /= 1.7;
            if (i % 9 == 0) System.out.println(d);
        }
        d = 0.3;
        for (int i = 0; i < 640; i++) {
            d *= 1.61;
            if (i % 9 == 0) System.out.println(d);
        }
        System.out.println(half(3, 1.25, 10L));
        System.out.println(Math.pow(2, 10) + " " + Math.pow(1.5, 3) + " " + Math.pow(2, -1));
        System.out.println((int) Math.pow(10, 9) + " " + Math.pow(-3, 3) + " " + Math.pow(0, 0) + " " + Math.pow(2, -10));
        double sum = 0;
        for (int i = 0; i < 10; i++) sum += 0.1;
        System.out.println(sum);
        double[] a = new double[3];
        a[1] = 2.5;
        a[1]++;
        a[2] += a[1] * 2;
        System.out.println(a[0] + a[1] + a[2]);
        for (int i = 0; i < 100; i++) {
            double r = Math.random();
            if (r < 0 || r >= 1) System.out.println("bad random");
        }
    }
}
