// Apple's <mach/mach.h> and <mach/mach_vm.h> for Linux, as far as the library uses them: reading memory that may
// be gone without a fault, and asking what is mapped where (linux/compat.c).
#ifndef RSM_COMPAT_MACH_H
#define RSM_COMPAT_MACH_H

#include <stdint.h>

typedef int kern_return_t;
typedef unsigned int mach_port_t, vm_map_t, mach_msg_type_number_t;
typedef uint64_t mach_vm_address_t, mach_vm_size_t;
typedef int vm_prot_t, vm_region_flavor_t, boolean_t;
typedef int *vm_region_info_t;
#define KERN_SUCCESS 0
#define MACH_PORT_NULL 0
#define KERN_INVALID_ADDRESS 1
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#define VM_PROT_NONE 0
#define VM_PROT_READ 1
#define VM_PROT_WRITE 2
#define VM_PROT_EXECUTE 4

typedef struct {
  vm_prot_t protection, max_protection;
  unsigned int inheritance;
  boolean_t shared, reserved;
  uint64_t offset;
  int behavior;
  unsigned short user_wired_count;
} vm_region_basic_info_data_64_t;
#define VM_REGION_BASIC_INFO_64 9
#define VM_REGION_BASIC_INFO_COUNT_64 ((mach_msg_type_number_t)(sizeof(vm_region_basic_info_data_64_t) / sizeof(int)))

mach_port_t rsm_mach_task_self(void);
#define mach_task_self() rsm_mach_task_self()
uint64_t rsm_vm_page_size(void);
#define vm_page_size rsm_vm_page_size()

// size bytes at address copied to data: 0 with *got the bytes copied, or an error when none of it is readable
kern_return_t mach_vm_read_overwrite(vm_map_t task, mach_vm_address_t address, mach_vm_size_t size, mach_vm_address_t data,
                                     mach_vm_size_t *got);
// The mapping that holds *address, or the next one after it: its start and size, and what it allows. An error past
// the last one.
kern_return_t mach_vm_region(vm_map_t task, mach_vm_address_t *address, mach_vm_size_t *size, vm_region_flavor_t flavor,
                             vm_region_info_t info, mach_msg_type_number_t *count, mach_port_t *object);
kern_return_t mach_vm_protect(vm_map_t task, mach_vm_address_t address, mach_vm_size_t size, boolean_t set_maximum, vm_prot_t protection);

#endif
