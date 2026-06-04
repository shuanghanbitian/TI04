//#############################################################################
//
// FILE:   buck_main.c
//
// TITLE:  This is the main file for the solution
//         Additional solution support files are
//             <solution>.c -> solution source file
//             <solution>.h -> solution header file
//             <solution>_settings.h -> powerSUITE generated settings
//             <solution>_hal.c -> device drivers source file
//             <solution>_hal.h -> device drivers header file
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

//*****************************************************************************
// includes section
//*****************************************************************************
#include <buck.h>
#include <buck_lfu.h>

extern void __TI_init_stack();
//
//---  State Machine Related ---
//
uint16_t vTimer0[4];         // Virtual Timers based on CPU Timer 0 (A events)
uint16_t vTimer1[4];         // Virtual Timers based on CPU Timer 1 (B events)
uint16_t vTimer2[4];         // Virtual Timers based on CPU Timer 2 (C events)

//
// Variable declarations for state machine
//
void (*Alpha_State_Ptr)(void); // Base States pointer
void (*A_Task_Ptr)(void);      // State pointer A branch
void (*B_Task_Ptr)(void);      // State pointer B branch
void (*C_Task_Ptr)(void);      // State pointer C branch

//
// State Machine function prototypes
//------------------------------------
// Alpha states
//
void A0(void);  //state A0
void B0(void);  //state B0
void C0(void);  //state C0

//
// A branch states
//
void A1(void);  //state A1
void A2(void);  //state A2
void A3(void);  //state A3

//
// B branch states
//
void B1(void);  //state B1
void B2(void);  //state B2
void B3(void);  //state B3

//
// C branch states
//
void C1(void);  //state C1
void C2(void);  //state C2
void C3(void);  //state C3

//
// main() function
//
void main(void)
{

    if(lfuSwitch != BUCK_APP_LFU_ENABLED)
    {

        //
        // Set up the basic device configuration such as initializing PLL,
        // copying code from FLASH to RAM, and initializing the CPU timers that
        // are used in the background A, B, C tasks
        //
        BUCK_HAL_setupDevice();

        //
        // Setup Profiling GPIO
        //
        BUCK_HAL_setupProfilingGPIOs();
        //
        // Place actuation pins (ePWM signals that control the
        // synchronous buck and active load) in a safe state for the system.
        // The pins are configured for GPIO function with static low output
        // while the system is initialized.
        //
        BUCK_HAL_setupSyncBuckPinsGpio();
        BUCK_HAL_setupActiveLoadPinGPIO();

        //
        // Stop ePWM clocks
        //
        BUCK_HAL_disableEpwmCounting();

        //
        // Set up ePWM for synchronous buck and active load control.
        // Include comparator monitoring of the inductor current feedback
        // signal (ILFB) for over-current trip protection.
        //
        BUCK_HAL_setupSyncBuckPwm();
        BUCK_HAL_setupSyncBuckTripAction();
        BUCK_HAL_setupActiveLoadPWM();
        BUCK_setupHrpwmMepScaleFactor();

        //
        // Configure the embedded ADC to sample Vin, Vout, ILFB, and ILFB_AVG
        //
        BUCK_HAL_setupAdc();
        BUCK_HAL_setupAdcTrigger();

        //
        // Configure SFRA library
        //
        BUCK_setupSfra();
        BUCK_setupSfraGui();

        //
        // Start ePWM clocks
        //
        BUCK_HAL_enableEpwmCounting();

        //
        // Switch actuation pins over to ePWM function
        //
        BUCK_HAL_setupSyncBuckPinsEpwm();
        BUCK_HAL_setupActiveLoadPinEPWM();

        //
        // Clear spurious trip of over-current protection
        //
        BUCK_HAL_clearOverCurrentTripFlag();

        BUCK_LFU_initFlashAPI();

        //
        // Initialize global variables used in solution
        //

        BUCK_initGlobals();
        BUCK_initUserVariables();
        BUCK_initProgramVariables();

        //
        // Configure DCL library
        //
        BUCK_setupDcl();

		// Doing this after setting up the DCL library
		// since the DCL library sets the active coefficients
		// so we need to overwrite them here

	#ifdef NEW_CONTROL_LOOP
        BUCK_initControlLoopGlobals();
	#endif

        //
        // Tasks State-machine initialization
        // Function pointer init
        //
        Alpha_State_Ptr = &A0;
        A_Task_Ptr = &A1;
        B_Task_Ptr = &B1;
        C_Task_Ptr = &C1;

        //
        // Configure and enable system interrupt
        //
        BUCK_HAL_setupInterrupt();
    }
	
    if(lfuSwitch == BUCK_APP_LFU_ENABLED)
    {

        //
        // Tasks State-machine initialization
        // Function pointer init
        //

        init_lfu();

#ifdef NEW_CONTROL_LOOP
    BUCK_initControlLoopGlobals();
#endif


        #ifdef BUCK_CONTROL_RUNNING_ON_CPU
            // LFUswitch as soon as ISR ends (beginning of idle time)
            lfuSwitch_start = Lfu_switch_wait_for_isr;
            while(lfuSwitch_start != Lfu_switch_ready_to_switch)
            {

            };
            lfuSwitch_start = Lfu_switch_notready;

        #else
            // Read BGSTART
            if(BUCK_LFU_getBackgroundTaskControlRegister(CLA1_BASE) == 0)
            {
            // CLA background task isn't running or pending, ready to switchover

            } else {
            // else, need to wait until end-of-task interrupt
            // and corresponding ISR to set flag to indicate ok to switch
            lfuSwitch_start = Lfu_switch_waiting_to_switch_cla;
            while(lfuSwitch_start != Lfu_switch_ready_to_switch_cla)
            {

            };
            }
        #endif

        // disable interrupts prior to modifying PIE vectors/MVECT
        EALLOW;
        DINT;  // Disable Global interrupt INTM
        EDIS;

        //Set GPIO to indicate LFUSwitch begin
        BUCK_HAL_setProfilingGPIO2();

        // Function pointer updates
        Alpha_State_Ptr = &A0;
        A_Task_Ptr = &A1;
        B_Task_Ptr = &B1;
        C_Task_Ptr = &C1;

        // for LFU: PIE vector specific initialization occurs here
        BUCK_LFU_setupISRs();

#ifdef BUCK_CONTROL_RUNNING_ON_CLA
        // for LFU: CLA specific initialization occurs here
        BUCK_LFU_setupCLALFU();
#endif

        // Stack initialization
        __TI_init_stack();
        //Reset GPIO to indicate LFUswitch end
        BUCK_HAL_resetProfilingGPIO2();
        // enable interrupts after modifying PIE vectors/MVECT
        EALLOW;
        EINT;  // Enable Global interrupt INTM
        EDIS;

    }

    //
    // Configure the run LED GPIO
    //
    BUCK_HAL_setupRunLed();

    //
    // Configure the SCIA Port to enable LFU commands
    // Note that this will wait on Auto-baud lock
    // So disable? auto-baud lock to allow background loop to run
    BUCK_LFU_setupSCIAPort();

    //
    // Once init is complete, clear lfuSwitch
    //
    BUCK_LFU_clearLFUSwitch();

    //
    // Background loop with periodic branches to state-machine tasks.
    // Frequency of task branching is configured in setupDevice() routine.
    //
    for(;;)
    {
        //
        // LFU processing, if command sent by Host
        //

        BUCK_LFU_runLFU();

        //
        // Background state machine entry & exit point
        //
        (*Alpha_State_Ptr)();   // jump to an Alpha state (A0,B0,...)
    }
} //END MAIN CODE

//
// ISR1() interrupt function
// Code section Pragma places the specific function in the section ,
// and if function calls within this are inlined they also get included
//
#ifdef BUCK_CONTROL_RUNNING_ON_CPU

#pragma CODE_SECTION(ISR1,"isrcodefuncs");
#pragma INTERRUPT(ISR1, HPI)
interrupt void ISR1(void)
{

    if(lfuSwitch_start == Lfu_switch_wait_for_isr)
    {
        lfuSwitch_start = Lfu_switch_ready_to_switch;
    }

    //
    // ISR is triggered by the ADC every EPWM cycle after Vout is sampled.
    // ADC should sample early enough in the cycle for the ISR to write
    // the updated actuation values before the shadow loads take place.
    //
    BUCK_runIsr();
}

#endif
//
//=============================================================================
//  STATE-MACHINE SEQUENCING AND SYNCRONIZATION FOR SLOW BACKGROUND TASKS
//=============================================================================
//
//
//--------------------------------- FRAME WORK --------------------------------
//
void A0(void)
{
    //
    // loop rate synchronizer for A-tasks
    //
    if(GET_TASKA_TIMER_OVERFLOW_STATUS == 1)
    {
        CLEAR_TASKA_TIMER_OVERFLOW_FLAG;    // clear flag

        //
        // jump to an A Task (A1,A2,A3,...)
        //
        (*A_Task_Ptr)();

        vTimer0[0]++;           // virtual timer 0, instance 0 (spare)
    }
    Alpha_State_Ptr = &B0;      // Comment out to allow only A tasks
}

void B0(void)
{
    //
    // loop rate synchronizer for B-tasks
    //
    if(GET_TASKB_TIMER_OVERFLOW_STATUS  == 1)
    {
        CLEAR_TASKB_TIMER_OVERFLOW_FLAG;                // clear flag

        //
        // jump to an B Task (B1,B2,B3,...)
        //
        (*B_Task_Ptr)();

        vTimer1[0]++;           // virtual timer 1, instance 0 (spare)
    }

    Alpha_State_Ptr = &C0;      // Allow C state tasks
}

void C0(void)
{
    //
    // loop rate synchronizer for C-tasks
    //
    if(GET_TASKC_TIMER_OVERFLOW_STATUS  == 1)
    {
        CLEAR_TASKC_TIMER_OVERFLOW_FLAG;                // clear flag

        //
        // jump to an C Task (C1,C2,C3,...)
        //
        (*C_Task_Ptr)();

        vTimer2[0]++;           // virtual timer 2, instance 0 (spare)
    }

    Alpha_State_Ptr = &A0;      // Return to A state tasks
}

//
//=============================================================================
//  A - TASKS (executed at 1kHz)
//=============================================================================
//
void A1(void)
{
    //
    // Calculate the effective ePWM duty or Vout setting based on a
    // combination of user input and maximum slew rate allowed
    //
    #if(BUCK_LAB_NUMBER == BUCK_LAB_OPEN_LOOP_VMC)
        BUCK_updateDutyTarget();
        BUCK_updateDutySlewed();
    #elif(BUCK_LAB_NUMBER == BUCK_LAB_OPEN_LOOP_PCMC)
        BUCK_updateDacTarget();
        BUCK_updateDacSlewed();
    #else
        BUCK_updateVoutTarget();
        BUCK_updateVoutSlewed();
    #endif

    //
    // Execute task A2 the next time CpuTimer0 decrements to 0
    //
    A_Task_Ptr = &A2;
}

void A2(void)
{
    //
    // Service SCI link for SFRA GUI
    //
    BUCK_SFRA_GUI_RUN_COMMS(&BUCK_sfra);

    //
    // Execute task A3 the next time CpuTimer0 decrements to 0
    //
    A_Task_Ptr = &A3;
}

void A3(void)
{
    //
    // Calibrate HRPWM MEP Scale Factor
    //
    BUCK_updateHrpwmMepScaleFactor();

    //
    // Execute task A1 the next time CpuTimer0 decrements to 0
    //
    A_Task_Ptr = &A1;
}

//
//=============================================================================
//  B - TASKS (executed at 100Hz)
//=============================================================================
//
void B1(void)
{
    //
    // Toggle on-board LED to indicate program execution
    //
    BUCK_HAL_toggleRunLed();

    //
    // Execute task B2 the next time CpuTimer1 decrements to 0
    //
    B_Task_Ptr = &B2;
}

void B2(void)
{
    //
    // Manage SFRA sweep
    //
    BUCK_SFRA_RUN_BACKGROUND(&BUCK_sfra);

    //
    // Execute task B3 the next time CpuTimer1 decrements to 0
    //
    B_Task_Ptr = &B3;
}

void B3(void)
{
    //
    // SPARE
    //

    //
    // Execute task B1 the next time CpuTimer1 decrements to 0
    //
    B_Task_Ptr = &B1;
}

//
//=============================================================================
//  C - TASKS (executed at 10Hz)
//=============================================================================
//
void C1(void)
{
    //
    // Update user variables to show the state of over-current trip status
    // and most recent ADC readings of Vin, Vout, ILFB, and ILFB_AVG
    //
    BUCK_updateOverCurrentStatus();
    BUCK_updateSensedValues();

    //
    // Execute task C2 the next time CpuTimer2 decrements to 0
    //
    C_Task_Ptr = &C2;
}

void C2(void)
{
    //
    // Update the over-current trip limit and PID coefficients based on
    // user input variables
    //
    BUCK_updateOverCurrentLimit();
    BUCK_updateControllerCoefficients();

    //
    // Execute task C3 the next time CpuTimer2 decrements to 0
    //
    C_Task_Ptr = &C3;
}

void C3(void)
{
    //
    // Update the operation of the active load resistor based on
    // user input variables
    //
    BUCK_updateActiveLoad();
    BUCK_processIsrDutyUpdateMarginStats();
    BUCK_updateVoutLog();

    //
    // Execute task C1 the next time CpuTimer2 decrements to 0
    //
    C_Task_Ptr = &C1;
}

//
// End of buck_main.c
//
