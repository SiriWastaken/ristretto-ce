import java.util.Scanner;

public class Guess {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        int secret = (int) (Math.random() * 100) + 1;
        int tries = 0;

        System.out.println("Guess 1 to 100");
        while (true) {
            int guess = in.nextInt();
            tries++;
            if (guess == secret) break;
            System.out.println(guess < secret ? "Higher" : "Lower");
        }
        System.out.println("Got it in " + tries);
    }
}
