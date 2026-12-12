#include "syscalls.h"

// 64-bit System V AMD64 ABI syscall convention:
// syscall number: rax
// args: rdi, rsi, rdx, r10, r8, r9
// return: rax

static ipc_message_t ipc_send_buffer;

int ipc_send_msg_msg(uint32_t type, uint32_t flags, uint32_t receiver_pid,
                     uint32_t data_len, const void* data) {
    if (data_len > IPC_MAX_DATA_SIZE || (data_len && !data))
        return -1;

    ipc_send_buffer.type = type;
    ipc_send_buffer.target = receiver_pid;
    ipc_send_buffer.size = data_len;
    ipc_send_buffer.sequence = flags;
    const uint8_t* src = (const uint8_t*)data;
    for (uint32_t i = 0; i < data_len; i++)
        ipc_send_buffer.data[i] = src[i];

    int64_t result;
    __asm__ volatile (
        "syscall"
        : "=a" (result)
        : "a" ((uint64_t)SYS_IPC_SEND_MSG),
          "D" ((uint64_t)receiver_pid),
          "S" ((uint64_t)&ipc_send_buffer)
        : "rcx", "r11", "memory"
    );
    return (int)result;
}

int ipc_receive_msg(ipc_message_t* msg, int timeout_ms) {
    int64_t result;
    __asm__ volatile (
        "syscall"
        : "=a" (result)
        : "a" ((uint64_t)SYS_IPC_RECEIVE),
          "D" ((uint64_t)msg)
        : "rcx", "r11", "memory"
    );
    (void)timeout_ms;
    return (int)result;
}

void thread_yield(void) {
    __asm__ volatile (
        "syscall"
        :
        : "a" ((uint64_t)SYS_THREAD_YIELD)
        : "rcx", "r11"
    );
}

int address_map(uint64_t vaddr, uint64_t paddr, uint32_t flags) {
    int64_t result;
    __asm__ volatile (
        "syscall"
        : "=a" (result)
        : "a" ((uint64_t)SYS_ADDRESS_MAP),
          "D" (vaddr),
          "S" (paddr),
          "d" ((uint64_t)flags)
        : "rcx", "r11", "memory"
    );
    return (int)result;
}

int irq_wait(uint32_t irq_num) {
    int64_t result;
    __asm__ volatile (
        "syscall"
        : "=a" (result)
        : "a" ((uint64_t)SYS_IRQ_WAIT),
          "D" ((uint64_t)irq_num)
        : "rcx", "r11"
    );
    return (int)result;
}

uint64_t mm_alloc_pages(uint32_t count) {
    uint64_t result;
    __asm__ volatile (
        "syscall"
        : "=a" (result)
        : "a" ((uint64_t)SYS_MM_ALLOC_PAGES),
          "D" ((uint64_t)count)
        : "rcx", "r11", "memory"
    );
    return result;
}

void mm_free_pages(uint64_t address, uint32_t count) {
    __asm__ volatile (
        "syscall"
        :
        : "a" ((uint64_t)SYS_MM_FREE_PAGES),
          "D" (address),
          "S" ((uint64_t)count)
        : "rcx", "r11", "memory"
    );
}
