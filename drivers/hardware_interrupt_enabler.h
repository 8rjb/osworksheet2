#ifndef INCLUDE_HARDWARE_INTERRUPT_ENABLER_H
#define INCLUDE_HARDWARE_INTERRUPT_ENABLER_H

void enable_hardware_interrupts();
void disable_hardware_interrupts();

/* Called with interrupts disabled. Returns with them disabled again. */
void wait_for_hardware_interrupt(void);

#endif /* INCLUDE_USER_MODE_H */