//#############################################################################
//
// FILE:  buck_lfu.h
//
// TITLE: Solution LFU (including hardware) abstraction layer
//        Low level functions and resources with hardware dependencies
//
//#############################################################################
// $TI Release: TIDM_02011 v2.00.02.00 $
// $Release Date: Tue Aug 26 14:08:29 CDT 2025 $
// $Copyright:
// Copyright (C) 2025 Texas Instruments Incorporated - http://www.ti.com/
//
// ALL RIGHTS RESERVED
// $
//#############################################################################

#ifndef BUCK_LFU_H
#define BUCK_LFU_H

#ifdef __cplusplus

extern "C" {
#endif

//
//=============================================================================
// includes
//=============================================================================
//
#include "buck_hal.h"

#ifndef __TMS320C28XX_CLA__

//
// allows interfacing with the Flash API library
//
#include "F021_F28004x_C28x.h"

#endif
//*****************************************************************************
//defines
//*****************************************************************************

//
//=============================================================================
// typdefs and externs
//=============================================================================
//

//
// enables a mini state machine that is activated prior to LFU switchover
//
typedef enum {
    Lfu_switch_notready    = 0,
    Lfu_switch_wait_for_isr  = 1,
    Lfu_switch_ready_to_switch = 2,
    Lfu_switch_waiting_to_switch_cla = 3,
    Lfu_switch_ready_to_switch_cla = 4,
} BUCK_LFUSwitch_EnumType;

//
//=============================================================================
// variables
//=============================================================================
//

//
// indicates if an LFU request has been made by the host
//
extern uint16_t lfuSwitch;

//
// indicates the status of the LFU
//
extern volatile uint16_t lfuSwitch_start;

//
//=============================================================================
// Function prototypes from LFU source
//=============================================================================
//
extern void init_lfu(void);
//
// CLA Tasks
//
__attribute__((interrupt))  void Cla1Task1();
__attribute__((interrupt))  void Cla1BackgroundTask();

//
// SCI comms between LFU command Host and Target device
//
void BUCK_LFU_setupSCIAPort(void);

//
// ISR for SCI Receive interrupt
//
interrupt void BUCK_LFU_SCIARxISR(void);

//
// ISR for end-of-task interrupt from CLA Background task to CPU
//
interrupt void BUCK_LFU_CLA_BGRND_ISR(void);

//
// Background task function that monitors for LFU command from Host 
// and takes action on command
//
void BUCK_LFU_runLFU(void);

//
// Init Flash API
//
void BUCK_LFU_initFlashAPI(void);

//
// Clear LFU request after completion
//
void BUCK_LFU_clearLFUSwitch(void);

//
// Alternate entry point to program - used for LFU warm-start
//
void c_int_lfu(void);

//
// Declaration for main()
//
void main(void);

//
// Function Prototypes
//

//
//=============================================================================
// static inline functions
//=============================================================================
//

//
// Function to initialize PIE vectors after LFU switchover
//
#ifndef __TMS320C28XX_CLA__
#pragma FUNC_ALWAYS_INLINE(BUCK_LFU_setupISRs)
static inline void BUCK_LFU_setupISRs(void)
{
#if(BUCK_CONTROL_RUNNING_ON == C28x_CORE)
    Interrupt_register(BUCK_VOUT_ADC_ISR_TRIGGER, &BUCK_VOUT_ADC_ISR_FUNCTION);
#endif

    Interrupt_register(INT_SCIA_RX, &BUCK_LFU_SCIARxISR);
	
}
#endif

//
// Function to initialize CLA after LFU switchover
//
#ifndef __TMS320C28XX_CLA__
#pragma FUNC_ALWAYS_INLINE(BUCK_LFU_setupCLALFU)
static inline void BUCK_LFU_setupCLALFU(void)
{
    //
    // Suppressing #770-D conversion from pointer to smaller integer
    // The CLA address range is 16 bits so the addresses passed to the MVECT
    // registers will be in the lower 64KW address space. Turn the warning
    // back on after the MVECTs are assigned addresses
    //
    #pragma diag_suppress = 770
    CLA_mapTaskVector(CLA1_BASE , CLA_MVECT_1, (uint16_t)&Cla1Task1);
    CLA_mapBackgroundTaskVector(CLA1_BASE, (uint16_t)&Cla1BackgroundTask);
    #pragma diag_warning = 770

    #ifdef SW_TRIG_CLA_BGND_TASK
	//
    //disables hardware trigger for background task
	//
    CLA_disableHardwareTrigger(CLA1_BASE);
    CLA_setTriggerSource(CLA_TASK_8, CLA_TRIGGER_SOFTWARE);
	
	//
    // Enable the background task
	//
    CLA_enableBackgroundTask(CLA1_BASE);
	
	//
    // Start the background task
	//
    CLA_startBackgroundTask(CLA1_BASE);
	
    #else
	
    Interrupt_register(INT_CLA1_8, &BUCK_LFU_CLA_BGRND_ISR);
	
	//
    // Enable the background task
	//
    CLA_enableBackgroundTask(CLA1_BASE);
	
    #endif
}
#endif

//
// Function to read BGSTART bit of MCTLBGRND register of CLA to determine 
// if BGRND task is running or pending
//
#ifndef __TMS320C28XX_CLA__

#pragma FUNC_ALWAYS_INLINE(BUCK_LFU_getBackgroundTaskControlRegister);
static inline uint16_t BUCK_LFU_getBackgroundTaskControlRegister(uint32_t base)
{
    //
	// Return the background task control register value
	//
    return((HWREGH(base + CLA_O_MCTLBGRND) & (uint16_t)CLA_MCTLBGRND_BGSTART));
}
#endif

#ifdef __cplusplus
}
#endif                                  /* extern "C" */

#endif
