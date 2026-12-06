
#pragma once

#include "core/type.h"

#include <stdint.h>



//#define __GDT_H
//#define GDT_RING_0 0
#define GDT_RING_3 3

#define GDT_SELECTOR_CS_KERNEL 0x08
#define GDT_SELECTOR_DS_KERNEL 0x10

#define GDT_SELECTOR_DS_USER 0x1B
#define GDT_SELECTOR_CS_USER 0x23

#define GDT_SELECTOR_TSS 0x28


void gdt_init(void);
void gdt_set_kernel_stack(uint64_t stack_top);

/*
    class GDT {
        public:
            class SegDescrip {
                private:
                    uint32_t limit_lo;
                    uint32_t base_lo;
                    uint16_t type;
                    uint16_t base_hi;
                    uint16_t limit_flags_lo;
                    uint16_t vhi;
                
            public: SegDescrip(uint64_t base, uint64_t limit, uint16_t type);
            uint32_t Base();
            uint32_t Limit();
            } __attribute__((packed));

        SegDescrip nullSegSelect;
        SegDescrip unuseddSegSelect;
        SegDescrip codeSegSelect;
        SegDescrip dataSegSelect;

        public:
            GDT();
            ~GDT();

            uint16_t CodeSegSelect;
            uint16_t DataSegSelect;

            
            
    };

#endif*/
