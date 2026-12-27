public class Average {
    public static void main(String[] args) {
        int[] scores = {84, 91, 77, 95, 68};
        int total = 0;
        for (int score : scores) total += score;
        double average = (double) total / scores.length;

        double spread = 0;
        for (int score : scores) spread += Math.pow(score - average, 2);
        spread = Math.sqrt(spread / scores.length);

        System.out.println("Average: " + average);
        System.out.println("Std dev: " + spread);
    }
}
