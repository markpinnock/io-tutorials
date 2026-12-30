#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>


typedef struct {
    const char *data_path;
    size_t buffer_size;
    bool prefault;
} Config;

static bool get_env_var(char *env_var);

static void parse_args(Config *cfg, int argc, char *argv[]);

static int prefault_buffer(char *buffer, size_t size);

static double elapsed_seconds(struct timespec start, struct timespec end);

static void print_resource_usage(struct rusage start, struct rusage end);


int main(int argc, char *argv[]) {
    const size_t MIB = 1024UL * 1024UL;
    const size_t GIB = 1024UL * MIB;
    const size_t MAX_HEAP_BYTES = GIB;
    int status = EXIT_FAILURE;
    int fd = -1;
    char *buffer = NULL;
    Config cfg = {0};

    // Set environment variables
    bool verbose = get_env_var("VERBOSE");
    bool resource_usage = get_env_var("RESOURCE_USAGE");

    // Check and parse args
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "Usage: %s <path/to/data> <buffer_size> <pre-fault>\n", argv[0]);
        exit(status);
    }
    parse_args(&cfg, argc, argv);

    // Allocate memory and prefault if necessary
    if (cfg.buffer_size > MAX_HEAP_BYTES) {
        fprintf(
            stderr, "Buffer size must not exceed 1 GiB: got %.2f GiB\n",
            (cfg.buffer_size) / (double) GIB
        );
        exit(EXIT_FAILURE);
    }
    if (verbose) {
        printf("Using buffer size: %zu B\n", cfg.buffer_size);
    }
    buffer = malloc((size_t) cfg.buffer_size);
    if (buffer == NULL) {
        fprintf(stderr, "Could not allocate buffer\n");
        goto cleanup;
    }
    if (cfg.prefault) {
        if (verbose) {
            printf("Pre-faulting buffer pages\n");
        }
        if (prefault_buffer(buffer, cfg.buffer_size) == 1) {
            goto cleanup;
        }
    }

    // Set up timing and resource usage if needed
    struct timespec start_time, end_time;
    struct rusage start_resources, end_resources;

    // Open file and check for errors
    if ((fd = open(cfg.data_path, O_RDONLY)) == -1) {
        perror("Failed to load file");
        goto cleanup;
    }

    // Initialise counters
    ssize_t bytes_read = 0;
    size_t total_bytes_read = 0;
    size_t total_successful_reads = 0;

    // Read repeatedly until EOF
    if (clock_gettime(CLOCK_MONOTONIC, &start_time) == -1) {
        perror("Error starting clock");
        goto cleanup;
    }
    if (resource_usage && getrusage(RUSAGE_SELF, &start_resources) == -1) {
        perror("Error getting start resources");
        goto cleanup;
    }

    while ((bytes_read = read(fd, buffer, cfg.buffer_size)) > 0) {
        total_bytes_read += (size_t) bytes_read;
        total_successful_reads += 1;
    }
    if (bytes_read == -1) {
        perror("Failed to read file");
        goto cleanup;
    }

    if (clock_gettime(CLOCK_MONOTONIC, &end_time) == -1) {
        perror("Error stopping clock");
        goto cleanup;
    }
    if (resource_usage && getrusage(RUSAGE_SELF, &end_resources) == -1) {
        perror("Error getting end resources");
        goto cleanup;
    }

    // Print results and close file
    if (verbose) {
        printf(
            "Number of bytes read: %zu, number of successful reads: %zu\n",
            total_bytes_read, total_successful_reads
        );
    }

    double read_seconds = elapsed_seconds(start_time, end_time);
    if (read_seconds == 0) {
        fprintf(stderr, "Division by zero\n");
        goto cleanup;
    }
    double throughput = (double) total_bytes_read / read_seconds / MIB;
    printf(
        "Time elapsed (ms): %.4f, throughput: %.4f MiB/s\n",
        read_seconds * 1000, throughput
    );
    if (resource_usage) {
        print_resource_usage(start_resources, end_resources);
    }

    status = EXIT_SUCCESS;

    cleanup:
        if (fd != -1 && close(fd) == -1) {
            perror("Failed to close file");
            status = EXIT_FAILURE;
        }
        free(buffer);
        exit(status);
}


static bool get_env_var(char *env_var) {
    const char *env_var_val = getenv(env_var);
    if (
        env_var_val && (strcmp(env_var_val, "1") == 0 || strcmp(env_var_val, "true") == 0)
    ) {
        return true;
    }
    else if (
        env_var_val && (strcmp(env_var_val, "0") == 0 || strcmp(env_var_val, "false") == 0)
    ) {
        return false;
    }
    else {
        return false;
    }
}


static void parse_args(Config *cfg, int argc, char *argv[]) {
    cfg->data_path = argv[1];

    // Parse and check buffer size
    char *end;
    errno = 0;  // As we're calling a library function
    long buf = strtol(argv[2], &end, 10);

    if (end == argv[2]) {
        fprintf(stderr, "No digits found: got %s\n", end);
        exit(EXIT_FAILURE);
    }
    else if (errno == ERANGE) {
        perror("Overflow in requested buffer size");
        exit(EXIT_FAILURE);
    }
    else if (buf < 1) {
        fprintf(stderr, "Buffer size must be greater than 0: got %ld\n", buf);
        exit(EXIT_FAILURE);
    }
    else if (*end != 0) {
        fprintf(stderr, "Non-digit characters present: %s\n", end);
        exit(EXIT_FAILURE);
    }

    cfg->buffer_size = (size_t) buf;

    // Optionally, get prefault arg
    if (argc == 4) {
        cfg->prefault = (strcmp(argv[3], "1") == 0 || strcmp(argv[3], "true") == 0);
    }
}


static int prefault_buffer(char *buffer, size_t size) {
    long page_size;
    volatile char *vol_buffer = buffer;  // Ensure compiler doesn't overwrite

    if ((page_size = sysconf(_SC_PAGESIZE)) == -1) {
        perror("Failed to prefault buffer page.");
        return 1;
    }

    for (size_t i = 0; i < size; i += (size_t) page_size) {
        vol_buffer[i]= 0;
    }
    vol_buffer[size - 1] = 0;
    return 0;
}


static double elapsed_seconds(struct timespec start, struct timespec end) {
    const double nano = 1000000000.0;
    double seconds = end.tv_sec - start.tv_sec;
    double nano_seconds = end.tv_nsec - start.tv_nsec;
    return seconds + (nano_seconds / nano);
}


static void print_resource_usage(struct rusage start, struct rusage end) {
    const double micro = 1000000.0;
    long minflt = end.ru_minflt - start.ru_minflt;  // Minor page faults
    long majflt = end.ru_majflt - start.ru_majflt;  // Major page faults
    long utime_sec = end.ru_utime.tv_sec - start.ru_utime.tv_sec;  // User CPU time in s
    long utime_usec = end.ru_utime.tv_usec - start.ru_utime.tv_usec;  // User CPU time in us
    long stime_sec = end.ru_stime.tv_sec - start.ru_stime.tv_sec;  // System CPU time in s
    long stime_usec = end.ru_stime.tv_usec - start.ru_stime.tv_usec;  // System CPU time in us
    long nvcsw = end.ru_nvcsw - start.ru_nvcsw;  // Voluntary context switches
    long nivcsw = end.ru_nivcsw	- start.ru_nivcsw;  // Involuntary context switches
    printf(
        "\nResource usage\n==============\n"
        "Minor page faults: %ld\n"
        "Major page faults: %ld\n"
        "User CPU time (us): %.4f\n"
        "System CPU time (us): %.4f\n"
        "Voluntary context switches: %ld\n"
        "Involuntary context switches: %ld\n",
        minflt, majflt, utime_sec + (utime_usec / micro), stime_sec + (stime_usec / micro), nvcsw, nivcsw
    );
}
