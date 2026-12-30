# Module 1: Fundamentals of I/O
## Exercise 1
### Initial profiling results
Profiling results are in the table below for a 512 MiB file of binary data.
Each buffer size was run five times with the medians listed below.

| Buffer size | Expected reads | Time (ms)       | Throughput (MiB/s) |
| ----------- | -------------- | --------------- | ------------------ |
| 512 B       | 1,048,576      | 1111            | 461                |
| 4 KiB       | 131,072        | 176             | 2905               |
| 16 KiB      | 32,768         | 78              | 6561               |
| 64 KiB      | 8,192          | 56              | 9182               |
| 256 KiB     | 2,048          | 57              | 8965               |
| 1 MiB       | 512            | **56**          | **9212**           |
| 4 MiB       | 128            | 66              | 7772               |

Performances increases with buffer size up to 1 MiB and drops off afterwards.
The overhead of system calls drops off and becomes insignificant next to data transfer.
In addition, as buffer size increases, the likelihood of CPU cache eviction increases.

A simple model is:

T ~= N * t + D / B

where N is number of system calls and t is the time taken for one system call. D is the amount of
data to be transferred, while B is the bandwidth.
Since the total amount of data is constant, we can subtract the execution times of two configurations
to estimate the per-call overhead.

For the 512 B and 4 KiB results:

DeltaT = 1.111 - 0.176 = 0.935

DeltaN = 1,048,576 - 131,072 = 917,504

Therefore:

t ~= 0.935 / 917,504 = 1.02 µs

Repeating this calculation for adjacent configurations:

| Comparison       | Est. per-read overhead |
| ---------------- | ---------------------- |
| 512 B vs 4 KiB   | 1.02 µs                |
| 4 KiB vs 16 KiB  | 1.00 µs                |
| 16 KiB vs 64 KiB | 0.90 µs                |

This is not the isolated cost of executing the syscall instruction.
It also includes the libc wrapper, kernel file descriptor lookup, VFS processing,
per-read bookkeeping and the application loop.

### Further profiling results
The above profiling was re-run with a tighter range (10 runs each) to investigate the plateau. They are reported as "q50 [q5, q95]". **Bold** indicates the best, although quantiles are broadly similar to those around, and *italics* indicate the worst.

| Buffer size | Time (ms)       | Throughput (MiB/s)    |
| ----------- | --------------- | --------------------- |
| 32 KiB      | 73 [64, 82]     | 7094 [6242, 8062]     |
| 64 Ki       | 61 [56, 68]     | 8427 [7543, 9083]     |
| 128 KiB     | **58 [57, 62]** | **8794 [8278, 8894]** |
| 256 KiB     | 63 [60, 66]     | 8171 [7785, 8542]     |
| 512 KiB     | 58 [58, 69]     | 8653 [7440, 8825]     |
| 1 MiB       | 60 [58, 62]     | 8585 [8256, 8845]     |
| 2 MiB       | 67 [63, 89]     | 7605 [5763, 8044]     |
| 4 MiB       | *79 [76, 81]*   | *6482 [6298, 6721]*   |

It confirms the plateau seen between 64 KiB and 1 MiB. A size of 4 MiB appears to be markedly worse. There was no performance benefit from pre-faulting the buffer pages.

User/system time was 0.0s/0.06s for a 1 MiB buffer and 0.35s/0.6s for a 512 B buffer (data size 512 MiB). Fewer syscalls are made with larger buffers, and fewer loops are required in the calling process.
