/*
 * feather-agent-exec: Kernel-enforced capability sandbox & hash-chained
 * action ledger for FeatherOS /run and /agent tasks.
 *
 * Enforces:
 *   - PR_SET_NO_NEW_PRIVS
 *   - seccomp-bpf syscall deny-list (ptrace, mount, bpf, kexec_load, init_module)
 *   - Landlock filesystem ruleset (read-only system dirs, rw workspace/tmp)
 *   - cgroups v2 resource limits (memory.max, cpu.max, pids.max) when available
 *   - Tamper-evident SHA-256 hash-chained audit ledger
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/landlock.h>
#include <linux/seccomp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* ---- Compact self-contained SHA-256 for hash-chained ledger ---- */
static const uint32_t K256[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
#define ROR32(x,n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_block(uint32_t s[8], const uint8_t b[64]) {
    uint32_t w[64], a, b0, c, d, e, f, g, h, t1, t2;
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)b[i*4]<<24)|((uint32_t)b[i*4+1]<<16)|((uint32_t)b[i*4+2]<<8)|b[i*4+3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROR32(w[i-15],7) ^ ROR32(w[i-15],18) ^ (w[i-15]>>3);
        uint32_t s1 = ROR32(w[i-2],17) ^ ROR32(w[i-2],19) ^ (w[i-2]>>10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    a=s[0]; b0=s[1]; c=s[2]; d=s[3]; e=s[4]; f=s[5]; g=s[6]; h=s[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = ROR32(e,6) ^ ROR32(e,11) ^ ROR32(e,25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        t1 = h + S1 + ch + K256[i] + w[i];
        uint32_t S0 = ROR32(a,2) ^ ROR32(a,13) ^ ROR32(a,22);
        uint32_t maj = (a & b0) ^ (a & c) ^ (b0 & c);
        t2 = S0 + maj;
        h=g; g=f; f=e; e=d+t1; d=c; c=b0; b0=a; a=t1+t2;
    }
    s[0]+=a; s[1]+=b0; s[2]+=c; s[3]+=d; s[4]+=e; s[5]+=f; s[6]+=g; s[7]+=h;
}

static void sha256_hex(const uint8_t *data, size_t len, char out[65]) {
    uint32_t s[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    uint8_t blk[64];
    size_t i = 0;
    while (i + 64 <= len) { sha256_block(s, data + i); i += 64; }
    size_t rem = len - i;
    memset(blk, 0, 64);
    if (rem) memcpy(blk, data + i, rem);
    blk[rem] = 0x80;
    if (rem >= 56) { sha256_block(s, blk); memset(blk, 0, 64); }
    uint64_t bits = (uint64_t)len * 8ULL;
    for (int j = 0; j < 8; j++) blk[63 - j] = (uint8_t)((bits >> (j * 8)) & 0xff);
    sha256_block(s, blk);
    for (int j = 0; j < 8; j++) sprintf(out + j * 8, "%08x", s[j]);
    out[64] = '\0';
}

/* ---- Landlock helpers ---- */
static void add_landlock_path(int ruleset_fd, const char *path, uint64_t access) {
    int fd = open(path, O_PATH | O_CLOEXEC);
    if (fd < 0) return;
    struct landlock_path_beneath_attr attr = {
        .allowed_access = access,
        .parent_fd = fd,
    };
    syscall(__NR_landlock_add_rule, ruleset_fd, LANDLOCK_RULE_PATH_BENEATH, &attr, 0);
    close(fd);
}

static void apply_landlock(const char *tier, const char *workspace) {
#ifdef __NR_landlock_create_ruleset
    struct landlock_ruleset_attr attr = {
        .handled_access_fs =
            LANDLOCK_ACCESS_FS_EXECUTE |
            LANDLOCK_ACCESS_FS_WRITE_FILE |
            LANDLOCK_ACCESS_FS_READ_FILE |
            LANDLOCK_ACCESS_FS_READ_DIR |
            LANDLOCK_ACCESS_FS_REMOVE_DIR |
            LANDLOCK_ACCESS_FS_REMOVE_FILE |
            LANDLOCK_ACCESS_FS_MAKE_CHAR |
            LANDLOCK_ACCESS_FS_MAKE_DIR |
            LANDLOCK_ACCESS_FS_MAKE_REG |
            LANDLOCK_ACCESS_FS_MAKE_SOCK |
            LANDLOCK_ACCESS_FS_MAKE_FIFO |
            LANDLOCK_ACCESS_FS_MAKE_BLOCK |
            LANDLOCK_ACCESS_FS_MAKE_SYM |
            LANDLOCK_ACCESS_FS_REFER |
            LANDLOCK_ACCESS_FS_TRUNCATE
    };
    int abi = (int)syscall(__NR_landlock_create_ruleset, NULL, 0, LANDLOCK_CREATE_RULESET_VERSION);
    if (abi < 0) return;
    if (abi < 3) attr.handled_access_fs &= ~LANDLOCK_ACCESS_FS_TRUNCATE;
    if (abi < 2) attr.handled_access_fs &= ~LANDLOCK_ACCESS_FS_REFER;

    int rs = (int)syscall(__NR_landlock_create_ruleset, &attr, sizeof(attr), 0);
    if (rs < 0) return;

    uint64_t ro = LANDLOCK_ACCESS_FS_EXECUTE | LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR;
    uint64_t rw = ro | LANDLOCK_ACCESS_FS_WRITE_FILE | LANDLOCK_ACCESS_FS_REMOVE_DIR |
                  LANDLOCK_ACCESS_FS_REMOVE_FILE | LANDLOCK_ACCESS_FS_MAKE_DIR |
                  LANDLOCK_ACCESS_FS_MAKE_REG | LANDLOCK_ACCESS_FS_MAKE_SYM |
                  (abi >= 3 ? LANDLOCK_ACCESS_FS_TRUNCATE : 0);

    const char *ro_paths[] = {"/usr", "/bin", "/sbin", "/lib", "/lib64", "/etc", "/dev/null", "/dev/urandom", "/proc"};
    for (size_t i = 0; i < sizeof(ro_paths)/sizeof(ro_paths[0]); i++)
        add_landlock_path(rs, ro_paths[i], ro);

    if (strcmp(tier, "readonly") != 0) {
        add_landlock_path(rs, "/tmp", rw);
        if (workspace && *workspace) add_landlock_path(rs, workspace, rw);
    }
    syscall(__NR_landlock_restrict_self, rs, 0);
    close(rs);
#else
    (void)tier; (void)workspace;
#endif
}

/* ---- seccomp-bpf dangerous syscall filter ---- */
static void apply_seccomp(void) {
#if defined(__x86_64__)
    struct sock_filter filter[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_X86_64, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_ptrace, 6, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_kexec_load, 5, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_init_module, 4, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_finit_module, 3, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_mount, 2, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, __NR_bpf, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | (EPERM & 0x0000ffff)),
    };
    struct sock_fprog prog = {
        .len = (unsigned short)(sizeof(filter) / sizeof(filter[0])),
        .filter = filter,
    };
    prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog);
#endif
}

static void write_cgroup_val(const char *dir, const char *file, const char *val) {
    char path[320];
    snprintf(path, sizeof(path), "%s/%s", dir, file);
    int fd = open(path, O_WRONLY);
    if (fd < 0) return;
    ssize_t w = write(fd, val, strlen(val));
    (void)w;
    close(fd);
}

static void setup_cgroup(pid_t pid, int mem_mb, int cpu_pct, int pids_max) {
    char dir[256], buf[64];
    mkdir("/sys/fs/cgroup/featheros-agent.slice", 0755);
    snprintf(dir, sizeof(dir), "/sys/fs/cgroup/featheros-agent.slice/task-%d", (int)pid);
    if (mkdir(dir, 0755) != 0 && errno != EEXIST) return;

    snprintf(buf, sizeof(buf), "%lld", (long long)mem_mb * 1024LL * 1024LL);
    write_cgroup_val(dir, "memory.max", buf);
    snprintf(buf, sizeof(buf), "%d 100000", cpu_pct * 1000);
    write_cgroup_val(dir, "cpu.max", buf);
    snprintf(buf, sizeof(buf), "%d", pids_max);
    write_cgroup_val(dir, "pids.max", buf);
    snprintf(buf, sizeof(buf), "%d", (int)pid);
    write_cgroup_val(dir, "cgroup.procs", buf);
}

static void append_ledger(const char *tier, const char *cmd, int exit_code) {
    char ledger_path[1024];
    if (geteuid() == 0) {
        mkdir("/var/log/feather", 0755);
        snprintf(ledger_path, sizeof(ledger_path), "/var/log/feather/agent-ledger.jsonl");
    } else {
        const char *home = getenv("HOME");
        if (!home) home = "/tmp";
        char d1[512];
        snprintf(d1, sizeof(d1), "%s/.local/share/featheros", home);
        mkdir(d1, 0755);
        snprintf(ledger_path, sizeof(ledger_path), "%s/agent-ledger.jsonl", d1);
    }

    char prev_hash[65];
    memset(prev_hash, '0', 64);
    prev_hash[64] = '\0';

    FILE *rf = fopen(ledger_path, "r");
    if (rf) {
        char line[2048], last[2048] = {0};
        while (fgets(line, sizeof(line), rf)) {
            if (strlen(line) > 10) strcpy(last, line);
        }
        fclose(rf);
        char *p = strstr(last, "\"hash\":\"");
        if (p && strlen(p + 8) >= 64) memcpy(prev_hash, p + 8, 64);
    }

    time_t now = time(NULL);
    char payload[1536];
    snprintf(payload, sizeof(payload), "%ld|%s|%s|%d|%s", (long)now, tier, cmd, exit_code, prev_hash);
    char cur_hash[65];
    sha256_hex((const uint8_t *)payload, strlen(payload), cur_hash);

    FILE *wf = fopen(ledger_path, "a");
    if (wf) {
        fprintf(wf, "{\"ts\":%ld,\"tier\":\"%s\",\"cmd\":\"%s\",\"exit\":%d,\"prev\":\"%s\",\"hash\":\"%s\"}\n",
                (long)now, tier, cmd, exit_code, prev_hash, cur_hash);
        fclose(wf);
    }
}

int main(int argc, char **argv) {
    const char *tier = "workspace";
    const char *workspace = ".";
    int mem_mb = 512, cpu_pct = 50, pids_max = 64;
    int cmd_idx = -1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--tier") == 0 && i + 1 < argc) tier = argv[++i];
        else if (strcmp(argv[i], "--workspace") == 0 && i + 1 < argc) workspace = argv[++i];
        else if (strcmp(argv[i], "--mem-mb") == 0 && i + 1 < argc) mem_mb = atoi(argv[++i]);
        else if (strcmp(argv[i], "--cpu-pct") == 0 && i + 1 < argc) cpu_pct = atoi(argv[++i]);
        else if (strcmp(argv[i], "--pids") == 0 && i + 1 < argc) pids_max = atoi(argv[++i]);
        else if (strcmp(argv[i], "--") == 0) { cmd_idx = i + 1; break; }
        else { cmd_idx = i; break; }
    }

    if (cmd_idx < 0 || cmd_idx >= argc) {
        fprintf(stderr, "Usage: feather-agent-exec [--tier readonly|workspace|network|system-tx] [--workspace DIR] -- CMD [ARGS...]\n");
        return 2;
    }

    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
        if (strcmp(tier, "system-tx") != 0) {
            apply_landlock(tier, workspace);
            apply_seccomp();
        }
        execvp(argv[cmd_idx], &argv[cmd_idx]);
        _exit(127);
    }

    setup_cgroup(pid, mem_mb, cpu_pct, pids_max);
    int status = 0;
    waitpid(pid, &status, 0);
    int rc = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    append_ledger(tier, argv[cmd_idx], rc);
    return rc;
}
