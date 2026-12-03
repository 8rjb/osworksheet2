global enable_hardware_interrupts
enable_hardware_interrupts:
    sti
    ret

global disable_hardware_interrupts
disable_hardware_interrupts:
    cli
    ret

global wait_for_hardware_interrupt
wait_for_hardware_interrupt:
    sti     ; Enable maskable hardware interrupts.
    hlt     ; Sleep until an interrupt arrives.
    cli     ; Check the buffer again with interrupts disabled.
    ret