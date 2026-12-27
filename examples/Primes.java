public class Primes {
    public static void main(String[] args) {
        boolean[] composite = new boolean[200];

        for (int i = 2; i < composite.length; i++) {
            if (composite[i]) continue;
            System.out.print(i);
            System.out.print(" ");
            for (int j = i * i; j < composite.length; j += i) {
                composite[j] = true;
            }
        }
        System.out.println();
    }
}
