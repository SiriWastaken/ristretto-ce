public class Strings {
    static String repeat(String s, int n) {
        String out = "";
        for (int i = 0; i < n; i++) out += s;
        return out;
    }

    static String reverse(String s) {
        StringBuilder out = new StringBuilder();
        for (int i = s.length() - 1; i >= 0; i--) out.append(s.charAt(i));
        return out.toString();
    }

    static int color(String s) {
        switch (s) {
            case "red": return 1;
            case "green": return 2;
            case "Aa": return 3;
            case "BB": return 4;
            default: return -1;
        }
    }

    public static void main(String[] args) {
        String name = "Ristretto";
        String none = null;
        System.out.println(name + " " + 42 + ' ' + true + " " + 5L + " " + 2.50 + " " + none);
        System.out.println('a' + 1);
        System.out.println("" + 'a' + 1);
        System.out.println(repeat("ab", 5));
        System.out.println(reverse(name));
        System.out.println(name.length() + " " + name.isEmpty() + " " + "".isEmpty());
        System.out.println(name.equals("Ristretto") + " " + name.equals(none));
        System.out.println(reverse(reverse(name)).equals(name));
        System.out.println(name.compareTo("Rust") + " " + "b".compareTo("a") + " " + "ab".compareTo("abc"));
        System.out.println(name.indexOf("tt") + " " + name.indexOf('e') + " " + name.indexOf("z"));
        System.out.println(name.contains("stre") + " " + name.contains("java"));
        System.out.println(name.substring(4) + "|" + name.substring(2, 5) + "|" + name.substring(9) + "|");
        System.out.println("[" + "  hi there ".trim() + "]");
        System.out.println(name.toUpperCase() + name.toLowerCase());
        System.out.println(name.hashCode());
        System.out.println(color("red") + color("green") * 10 + color("Aa") * 100 + color("BB") * 1000);
        System.out.println(color("blue"));

        char[] letters = name.toCharArray();
        letters[0] = 'B';
        letters[1]++;
        System.out.println(String.valueOf(letters));
        for (char c : letters) System.out.print((int) c + ",");
        System.out.println();
        System.out.println(Integer.parseInt("-2147483648") + Integer.parseInt("+7"));
        System.out.println(Double.parseDouble("2.5e3") + " " + Double.toString(0.1));
        System.out.println(String.valueOf(3) + String.valueOf('x') + String.valueOf(false) + Integer.toString(9));
        System.out.println(Character.isDigit('7') + " " + Character.isLetter('7') + " " + Character.toUpperCase('q'));

        StringBuilder a = new StringBuilder("a");
        StringBuilder b = new StringBuilder("b");
        for (int i = 0; i < 20; i++) {
            a.append(i).append(b);
            b.append('-').append(a.length());
        }
        a.append(a.toString());
        System.out.println(a);
        System.out.println(b.toString() + b.length() + a.charAt(3));

        String[] words = {"delta", "alpha", "charlie", "bravo"};
        for (int i = 0; i < words.length; i++) {
            for (int j = i + 1; j < words.length; j++) {
                if (words[j].compareTo(words[i]) < 0) {
                    String t = words[i];
                    words[i] = words[j];
                    words[j] = t;
                }
            }
        }
        for (String w : words) System.out.print(w + " ");
        System.out.println();
        String[] empty = new String[2];
        System.out.println(empty[1]);
    }
}
