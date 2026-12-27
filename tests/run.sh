#!/bin/sh
# Good programs must print exactly what real Java prints.
# Bad programs must stop with the right error.
cd "$(dirname "$0")/.." || exit 1
out=build/tests
mkdir -p "$out"
failed=0

result() {
    if [ "$2" = 0 ]; then echo "ok    $1"; else echo "FAIL  $1"; failed=1; fi
}

for source in tests/*.java examples/*.java; do
    name=$(basename "$source" .java)
    [ "$name" = Guess ] && continue # random
    input=${source%.java}.txt
    [ -f "$input" ] || input=/dev/null
    javac --release 8 -Xlint:-options -d "$out" "$source" || exit 1
    java -cp "$out" "$name" < "$input" > "$out/$name.expected" 2>/dev/null
    build/ristretto "$out/$name.class" < "$input" > "$out/$name.actual"
    cmp -s "$out/$name.expected" "$out/$name.actual"
    result "$name" $?
done

while IFS='|' read -r name message body; do
    echo "public class $name { public static void main(String[] args) { $body } }" > "$out/$name.java"
    javac --release 8 -Xlint:-options -d "$out" "$out/$name.java" || exit 1
    build/ristretto "$out/$name.class" < /dev/null > "$out/$name.actual"
    [ $? = 1 ] && grep -q "Error: $message" "$out/$name.actual"
    result "$name" $?
done < tests/errors.txt

exit $failed
