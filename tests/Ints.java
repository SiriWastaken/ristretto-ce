public class Ints {
    static int big() { return 2147483647; }
    static int small() { return -2147483648; }
    static int id(int x) { return x; }

    static void ops(int a, int b) {
        System.out.println(a + b);
        System.out.println(a - b);
        System.out.println(a * b);
        System.out.println(a / b);
        System.out.println(a % b);
        System.out.println(a << b);
        System.out.println(a >> b);
        System.out.println(a >>> b);
        System.out.println(a & b);
        System.out.println(a | b);
        System.out.println(a ^ b);
        System.out.println(-a);
        System.out.println(~a);
        System.out.println(a == b);
        System.out.println(a != b);
        System.out.println(a < b);
        System.out.println(a >= b);
        System.out.println(a > b);
        System.out.println(a <= b);
    }

    public static void main(String[] args) {
        int[] values = {0, 1, -1, 7, -7, 127, 128, 32767, 32768, 8388607, 8388608,
                        16777216, -8388609, 123456789, big(), small()};
        for (int i = 0; i < values.length; i++) {
            for (int j = 1; j < values.length; j++) {
                ops(values[i], values[j]);
            }
            System.out.println((byte) values[i]);
            System.out.println((short) values[i]);
            System.out.println((int) (char) values[i]);
        }
        System.out.println(id(5) + id(100) + id(1000) + id(100000));
    }
}
