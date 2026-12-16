#!/bin/sh
set -u

MINISHELL="$(pwd)/minishell"
if [ ! -x "$MINISHELL" ]; then
    echo "FAIL: minishell binary not found. Run 'make' first."
    exit 1
fi

TMPDIR=$(mktemp -d)
trap 'rm -rf "$TMPDIR"' EXIT

PASS=0
FAIL=0

report_pass() {
    echo "[PASS] $1"
    PASS=$((PASS + 1))
}

report_fail() {
    echo "[FAIL] $1 ($2)"
    FAIL=$((FAIL + 1))
}

# 1. Harici komut calistirma
OUT=$(printf "echo hello_minishell\nexit\n" | "$MINISHELL")
if [ "$OUT" = "hello_minishell" ]; then
    report_pass "1. External command execution"
else
    report_fail "1. External command execution" "got '$OUT'"
fi

# 2. > ve >> yonlendirmeleri
cd "$TMPDIR" || exit 1
printf "echo test > out.txt\necho more >> out.txt\nexit\n" | "$MINISHELL" >/dev/null
EXPECTED=$(printf "test\nmore")
ACTUAL=$(cat out.txt 2>/dev/null || true)
if [ "$ACTUAL" = "$EXPECTED" ]; then
    report_pass "2. Output > and append >> redirection"
else
    report_fail "2. Output > and append >> redirection" "got '$ACTUAL'"
fi

# 3. < yonlendirmesi
echo "input_line" > input.txt
OUT=$(printf "cat < input.txt\nexit\n" | "$MINISHELL")
if [ "$OUT" = "input_line" ]; then
    report_pass "3. Input < redirection"
else
    report_fail "3. Input < redirection" "got '$OUT'"
fi

# 4. > out.txt 2>&1 vs 2>&1 > out.txt sirasi
cat << 'EOF' > redir_test.c
#include <stdio.h>
int main(void) {
    fprintf(stdout, "OUT_MSG\n");
    fprintf(stderr, "ERR_MSG\n");
    return 0;
}
EOF
gcc -Wall -Wextra redir_test.c -o redir_test

TERM_A=$(printf "./redir_test > f_a.txt 2>&1\nexit\n" | "$MINISHELL" 2>&1)
FILE_A=$(cat f_a.txt)
TERM_B=$(printf "./redir_test 2>&1 > f_b.txt\nexit\n" | "$MINISHELL" 2>&1)
FILE_B=$(cat f_b.txt)

if [ -z "$TERM_A" ] && echo "$FILE_A" | grep -q "OUT_MSG" && echo "$FILE_A" | grep -q "ERR_MSG" && \
   [ "$TERM_B" = "ERR_MSG" ] && [ "$FILE_B" = "OUT_MSG" ]; then
    report_pass "4. Redirection order (> file 2>&1 vs 2>&1 > file)"
else
    report_fail "4. Redirection order" "TERM_A='$TERM_A' TERM_B='$TERM_B' FILE_B='$FILE_B'"
fi

# 5. N> (3> ve 9>) yonlendirmesi
cat << 'EOF' > fd_test.c
#include <unistd.h>
#include <string.h>
int main(void) {
    const char *s3 = "FD3_DATA\n";
    const char *s9 = "FD9_DATA\n";
    write(3, s3, strlen(s3));
    write(9, s9, strlen(s9));
    return 0;
}
EOF
gcc -Wall -Wextra fd_test.c -o fd_test
printf "./fd_test 3> fd3.txt 9> fd9.txt\nexit\n" | "$MINISHELL" >/dev/null 2>&1
if [ "$(cat fd3.txt)" = "FD3_DATA" ] && [ "$(cat fd9.txt)" = "FD9_DATA" ]; then
    report_pass "5. Custom descriptor N> (3> and 9>) redirection"
else
    report_fail "5. Custom descriptor N> redirection" "fd3='$(cat fd3.txt)' fd9='$(cat fd9.txt)'"
fi

# 6. myls -F siniflandirmasi
mkdir -p ls_dir/sub
echo "plain" > ls_dir/reg.txt
echo "#!/bin/sh" > ls_dir/run.sh
chmod 755 ls_dir/run.sh
ln -s reg.txt ls_dir/sym.txt
LS_OUT=$(printf "myls -F ls_dir\nexit\n" | "$MINISHELL")
if echo "$LS_OUT" | grep -qx "sub/" && \
   echo "$LS_OUT" | grep -qx "reg.txt" && \
   echo "$LS_OUT" | grep -qx "run.sh\*" && \
   echo "$LS_OUT" | grep -qx "sym.txt@"; then
    report_pass "6. myls -F classification (/, @, *)"
else
    report_fail "6. myls -F classification" "got: $LS_OUT"
fi

# 7. mydu hard link takibi
mkdir -p du_dir/nested
printf "1234567890" > du_dir/a.bin
ln du_dir/a.bin du_dir/nested/a_hard.bin
printf "12345" > du_dir/nested/b.bin
DU_TRACKED=$(printf "mydu du_dir\nexit\n" | "$MINISHELL" | awk '{print $1}')
DU_UNTRACKED=$(printf "mydu -n du_dir\nexit\n" | "$MINISHELL" | awk '{print $1}')
if [ "$DU_TRACKED" = "15" ] && [ "$DU_UNTRACKED" = "25" ]; then
    report_pass "7. mydu hard link tracking (15 bytes tracked vs 25 bytes -n)"
else
    report_fail "7. mydu hard link tracking" "tracked=$DU_TRACKED untracked=$DU_UNTRACKED"
fi

# 8. mylink, mysymlink, myreadlink, mychmod, myumask
echo "link_data" > orig.txt
OUT_LINK=$(printf "mylink orig.txt hard.txt\nmysymlink orig.txt soft.txt\nmyreadlink soft.txt\nmychmod 0600 orig.txt\nmyumask 0027\nexit\n" | "$MINISHELL")
PERM=$(stat -c "%a" orig.txt)
if echo "$OUT_LINK" | grep -qx "orig.txt" && \
   echo "$OUT_LINK" | grep -q "umask changed: .* -> 0027" && \
   [ "$PERM" = "600" ] && [ -f hard.txt ]; then
    report_pass "8. mylink, mysymlink, myreadlink, mychmod, myumask"
else
    report_fail "8. File and link operations" "perm=$PERM out=$OUT_LINK"
fi

# 9. Acik fd varken unlink() davranisi
cat << 'EOF' > unlink_test.c
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

int main(void) {
    int fd = open("temp_unlink.txt", O_RDONLY);
    if (fd < 0) { perror("open"); return 1; }
    if (unlink("temp_unlink.txt") < 0) { perror("unlink"); close(fd); return 1; }

    struct stat st;
    if (stat("temp_unlink.txt", &st) == 0) {
        fprintf(stderr, "File name still exists in directory!\n");
        close(fd);
        return 1;
    }

    char buf[32];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    if (n <= 0) {
        fprintf(stderr, "Failed to read from unlinked open fd\n");
        close(fd);
        return 1;
    }
    buf[n] = '\0';
    printf("%s", buf);
    close(fd);
    return 0;
}
EOF
gcc -Wall -Wextra unlink_test.c -o unlink_test
printf "ALIVE_AFTER_UNLINK" > temp_unlink.txt
UNLINK_OUT=$(./unlink_test)
if [ "$UNLINK_OUT" = "ALIVE_AFTER_UNLINK" ] && [ ! -e temp_unlink.txt ]; then
    report_pass "9. Open fd readable after unlink()"
else
    report_fail "9. Open fd readable after unlink()" "got '$UNLINK_OUT'"
fi

# 10. mycat_bench cikti dogrulugu
dd if=/dev/urandom of=bench_src.bin bs=1024 count=256 status=none
printf "mycat_bench bench_src.bin bench_out\nexit\n" | "$MINISHELL" >/dev/null
BENCH_OK=1
for f in bench_out_A_1B bench_out_B_128B bench_out_B_1K bench_out_B_8K bench_out_B_64K \
         bench_out_C_char bench_out_D_128B bench_out_D_1K bench_out_D_8K bench_out_D_64K; do
    if ! cmp -s bench_src.bin "$f"; then
        BENCH_OK=0
        report_fail "10. mycat_bench output verification" "mismatch on $f"
        break
    fi
done
if [ "$BENCH_OK" -eq 1 ]; then
    report_pass "10. mycat_bench all 10 copy outputs match source"
fi

echo "----------------------------------------"
echo "Total: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]