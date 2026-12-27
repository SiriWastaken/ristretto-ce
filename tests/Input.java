import java.util.Scanner;

public class Input {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        System.out.print("Name? ");
        String name = in.nextLine();
        System.out.println("Hi " + name + "!");
        int a = in.nextInt();
        int b = in.nextInt();
        System.out.println(a + b);
        System.out.println("[" + in.nextLine() + "]");
        double d = in.nextDouble();
        System.out.println(d * 2);
        System.out.println(in.next() + "|" + in.next());
        System.out.println("[" + in.nextLine() + "]");
        System.out.println("[" + in.nextLine() + "]");
    }
}
