//#############################################################################
//
// FILE:  buck_lfu.c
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

#include <buck_lfu.h>

extern void __TI_init_stack();
extern void __TI_auto_init_warm();
//
//=============================================================================
// variables
//=============================================================================
//

// lfuSwitch: indicates when LFU is enabled
uint16_t lfuSwitch=0;

volatile uint16_t lfuSwitch_start = Lfu_switch_notready;


// checksum: Accumulates a checksum of every byte that is received
uint16_t checksum;

// command: Stores the command received from a host's packet
uint16_t command;

// data: In the case that a command is sent with data, 
// it is stored in the 'data' array
uint16_t data[10];

// length: In the case that a command is sent with data, 'length' stores
//         the length of the data sent from a host
uint16_t length;

void BUCK_LFU_setupSCIAPort(void)
{

    if(lfuSwitch != BUCK_APP_LFU_ENABLED)
    {
        //
        // DEVICE_GPIO_PIN_SCITXDA is the SCI Tx pin.
        //
        GPIO_setMasterCore(DEVICE_GPIO_PIN_SCITXDA, GPIO_CORE_CPU1);
        GPIO_setPinConfig(DEVICE_GPIO_CFG_SCITXDA);
        GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCITXDA, GPIO_DIR_MODE_OUT);
        GPIO_setPadConfig(DEVICE_GPIO_PIN_SCITXDA, GPIO_PIN_TYPE_STD);
        GPIO_setQualificationMode(DEVICE_GPIO_PIN_SCITXDA, GPIO_QUAL_ASYNC);

        //
        // DEVICE_GPIO_PIN_SCIRXDA is the SCI Rx pin.
        //
        GPIO_setMasterCore(DEVICE_GPIO_PIN_SCIRXDA, GPIO_CORE_CPU1);
        GPIO_setPinConfig(DEVICE_GPIO_CFG_SCIRXDA);
        GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCIRXDA, GPIO_DIR_MODE_IN);
        GPIO_setPadConfig(DEVICE_GPIO_PIN_SCIRXDA, GPIO_PIN_TYPE_STD);
        GPIO_setQualificationMode(DEVICE_GPIO_PIN_SCIRXDA, GPIO_QUAL_ASYNC);
    }

    //
    // Perform software reset of the SCI port
    //
    SCI_performSoftwareReset(SCIA_BASE);

    //
    // Configure SCIA: 9600 baud, 1 stop bit, no parity
    // clock - 25000000
    // baud rate - 9600
    //
    SCI_setConfig(SCIA_BASE, 25000000, 9600, (SCI_CONFIG_WLEN_8 |
                                              SCI_CONFIG_STOP_ONE |
                                              SCI_CONFIG_PAR_NONE));
    //
    // Reset the SCI Tx and Rx channels
    //
    SCI_resetChannels(SCIA_BASE);

    //
    // Clear the SCI Rx FIFO interrupt status
    //
    SCI_clearInterruptStatus(SCIA_BASE, SCI_INT_RXFF);

    //
    // Enable SCI transmit and receive
    //
    SCI_enableModule(SCIA_BASE);

    //
    // Perform software reset of the SCI port
    //
    SCI_performSoftwareReset(SCIA_BASE);

    //
    // Hold the SCI Rx FIFO in reset by clearing the Rx FIFO reset bit
    //
    HWREG(SCIA_BASE + SCI_O_FFRX) &= ~SCI_FFRX_RXFIFORESET;

    //
    // Disable the SCI Rx FIFO interrupt
    //
    SCI_disableInterrupt(SCIA_BASE, SCI_INT_RXFF);

    //
    // Enable the SCI Rx FIFO
    //
    SCI_enableFIFO(SCIA_BASE);

    //
    // Set the SCI FIFO interrupt level. Only the Rx FIFO interrupt is
    // registered with a FIFO interrupt level of 10 bytes
    //
    SCI_setFIFOInterruptLevel(SCIA_BASE, SCI_FIFO_TX16,
                                   SCI_FIFO_RX10);
    //
    // Enable the RXRDY interrupt.
    //
    SCI_enableInterrupt(SCIA_BASE, SCI_INT_RXFF);
	
    //
    // Perform an autobaud lock.
    // SCI expects an 'a' or 'A' to lock the baud rate.
    //
    SCI_lockAutobaud(SCIA_BASE);

    //
    // Store the character received in order to echo back
    //
    uint16_t byteData = SCI_readCharBlockingFIFO(SCIA_BASE);

    //
    // Echo back to the host
    //
    SCI_writeCharBlockingFIFO(SCIA_BASE, byteData);
	
}

//
// sciaFlush - Waits until SCIA Tx is not busy
//
void sciaFlush(void)
{
    //
    // Wait while TX is busy.
    //
    while(SCI_isTransmitterBusy(SCIA_BASE))
    {
    }
}

//
// sendNAK - Transmits a NAK value to the host.
//
void sendNAK(void)
{
    //
    // Write Not Acknowledged (NAK) value to the host without using the FIFO
    //
    SCI_writeCharBlockingNonFIFO(SCIA_BASE, 0xA5);

    //
    // Wait for the Tx buffer to be empty
    //
    sciaFlush();
}

//
// sendACK - Transmits an ACK value to the host
//
void sendACK(void)
{
    //
    // Write Acknowledged (ACK) value to the host without using the FIFO
    //
    SCI_writeCharBlockingNonFIFO(SCIA_BASE, 0x2D);

    //
    // Wait for the Tx buffer to be empty
    //
    sciaFlush();
}

//
// sciaGetOnlyWordData - Fetches two bytes from the SCI-A
//                       port and puts them together to form a single
//                       16-bit value.  It is assumed that the host is
//                       sending the data in the order LSB followed by MSB.
//
uint16_t sciaGetOnlyWordData(void)
{
   uint16_t wordData;
   uint16_t byteData;

   wordData = 0x0000;
   byteData = 0x0000;

   //
   // Fetch the LSB and verify back to the host
   //
   wordData = SCI_readCharBlockingFIFO(SCIA_BASE);

   //
   // Fetch the MSB and verify back to the host
   //
   byteData = SCI_readCharBlockingFIFO(SCIA_BASE);

   //
   // Compute checksum.
   //
   checksum += wordData + byteData;

   //
   // Form the wordData from the MSB:LSB
   //
   wordData |= (byteData << 8);

   return wordData;
}

//
// sciGetPacket - Receives a packet from the host, returns the
//                command, and puts the data length in 'uint16_t* length'
//                and data in 'uint16_t* data'. The packet is received
//                from the SCI Rx FIFO.
//
uint16_t sciGetPacket(uint16_t* length, uint16_t* data)
{
    //
    // Check the packet header is correct
    //
    if(sciaGetOnlyWordData() != 0x1BE4)
    {
        //
        // Send NAK value to the host to indicate the packet header
        // was not correctly received
        //
        sendNAK();

        //
        // Start packet error
        //
        return(100);
    }

    //
    // Get the length of the data to be received
    //
    *length = sciaGetOnlyWordData();

    //
    // Initialize checksum before receiving the command and data; checksum
    // keeps a running total of each byte that is received
    //
    checksum = 0;

    //
    // Receive the command. Start accumulating a checksum of the command
    // and data
    //
    uint16_t command2 = sciaGetOnlyWordData();

    int i = 0;

    //
    // Receive data that the host may have sent.
    //
    for(i = 0; i < (*length)/2; i++)
    {
        *(data+i) = sciaGetOnlyWordData();
    }

    uint16_t dataChecksum = checksum;

    //
    // Compare application checksum to the checksum of the host
    //
    if(dataChecksum != sciaGetOnlyWordData())
    {
        //
        // Send NAK value to the host to indicate there is an
        // error with the checksum. The application checksum
        // doesn't match the host's checksum.
        //
        sendNAK();

        //
        // Checksum error
        //
        return(101);
    }
    if(sciaGetOnlyWordData() != 0xE41B)
    {
        //
        // Send NAK value to the host to indicate the end of the packet
        // was not correctly received
        //
        sendNAK();

        //
        // End packet error
        //
        return(102);
    }

    //
    // Acknowledge to the host that the packet was correctly received
    //
    sendACK();

    //
    // Return the command
    //
    return(command2);
}

interrupt void BUCK_LFU_SCIARxISR(void)
{
    //
    // Receive a command from the host's 10 byte packet
    //
    command = sciGetPacket(&length, data);

    //
    // Hold the SCI Rx FIFO in reset by clearing the Rx FIFO reset bit
    //
    HWREG(SCIA_BASE + SCI_O_FFRX) &= ~SCI_FFRX_RXFIFORESET;

    //
    // Enable the Rx FIFO. Takes the Rx FIFO out of a reset state.
    //
    SCI_enableFIFO(SCIA_BASE);

    //
    // Acknowledge the PIE interrupt.
    //
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP9);
}

interrupt void BUCK_LFU_CLA_BGRND_ISR(void)
{
    //check if there's an active LFU request
    //if there is, set a flag which indicates it is now ok to switchover

    if(lfuSwitch_start == Lfu_switch_waiting_to_switch_cla)
    {
        lfuSwitch_start = Lfu_switch_ready_to_switch_cla;
    }

    // Acknowledge the PIE interrupt.
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP11);
}

void BUCK_LFU_runLFU(void)
{
    //
    // If the command is the Live DFU command, branch to the appropriate
    // Live DFU function. The value of 0x0700 is the value of the Live DFU
    // command.
    //
    // If the Live DFU command is received, then the appropriate Live DFU
    // function is branched to in order to perform a firmware update. In
    // the BANK0 build configuration, the program counter branches to the
    // Live DFU function in Bank 0. In the BANK1 build configuration, the
    // program counter branches to the Live DFU function in Bank 1.
    //

    // Since this command is implemented in the background loop, 
	// the main ISR can still
    // run whenever the ADC interrupt occurs
    if(command == (uint16_t)0x0700)
    {
        // reset so the processing doesn't occur again
        command = 0;
        
        SCI_disableInterrupt(SCIA_BASE, SCI_INT_RXFF);

        //
        // Disable the Rx FIFO; the flash kernel does not use the Rx FIFO
        // enhancement
        //
        SCI_disableFIFO(SCIA_BASE);

        //
        // If a BANK0 build configuration is chosen, branch to the Live DFU
        // command in Bank 0
        //
        #ifdef BANK0
            asm("    LB 0x81000");
        #endif

        //
        // If a BANK1 build configuration is chosen, branch to the Live DFU
        // command in Bank 1
        //
        #ifdef BANK1
            asm("    LB 0x91000");
        #endif
    }

}

//
// exampleError - Error function that will halt the debugger when there is an
//                error while initializing the flash API
//
void exampleError(Fapi_StatusType status)
{
    //
    // Error code will be in the status parameter
    //
    __asm("    ESTOP0");
}

//
// initFlashAPI - Initializes the flash API
//
void BUCK_LFU_initFlashAPI(void)
{

    //
    // Enable writing to the EALLOW protected registers
    //
    EALLOW;

    //
    // oReturnCheck is used to store the status of the flash API
    //
    Fapi_StatusType oReturnCheck;

    //
    // Initialize the flash API
    //
    oReturnCheck = Fapi_initializeAPI(F021_CPU0_BASE_ADDRESS, 100);

    //
    // Check the status of the flash API for an error
    //
    if(oReturnCheck != Fapi_Status_Success)
    {
        exampleError(oReturnCheck);
    }

    //
    // Initialize the Flash Memory Controller (FMC) and banks for an erase or
    // program command
    //
    oReturnCheck = Fapi_setActiveFlashBank(Fapi_FlashBank0);

    //
    // Check the status of the flash API for an error
    //
    if(oReturnCheck != Fapi_Status_Success)
    {
        exampleError(oReturnCheck);
    }

    //
    // Disable writing to the EALLOW protected registers
    //
    EDIS;

}

void BUCK_LFU_clearLFUSwitch(void)
{
    lfuSwitch = 0;
}

// initialize PIE vector table, function pointers, and copy code from Flash to RAM prior to LFU switchover
void init_lfu(void)
{
    #if(BUCK_CONTROL_RUNNING_ON == C28x_CORE)
        //copy over ISR from Flash to RAM
        memcpy(&isrcodefuncsRunStart, &isrcodefuncsLoadStart,(size_t)&isrcodefuncsLoadSize);

        asm("    NOP");
        asm("    NOP");


    #else

        #ifdef BANK0
            // To modify LSRAM Program memory, CPU needs to be made the master
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS1, MEMCFG_LSRAMMASTER_CPU_ONLY);
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS2, MEMCFG_LSRAMMASTER_CPU_ONLY);

            // At device reset, setupCLA() does memcpy from Flash to RAM using linker symbols.
            memcpy((uint32_t *)&Cla1ProgRunStart, (uint32_t *)&Cla1ProgLoadStart,
                        (uint32_t)&Cla1ProgLoadSize );

            // Again make CLA shared master
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS1, MEMCFG_LSRAMMASTER_CPU_CLA1);
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS2, MEMCFG_LSRAMMASTER_CPU_CLA1);
        #endif

        #ifdef BANK1
            // To modify LSRAM Program memory, CPU needs to be made the master
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS3, MEMCFG_LSRAMMASTER_CPU_ONLY);
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS4, MEMCFG_LSRAMMASTER_CPU_ONLY);

            // At device reset, setupCLA() does memcpy from Flash to RAM using linker symbols.
            memcpy((uint32_t *)&Cla1ProgRunStart, (uint32_t *)&Cla1ProgLoadStart,
                        (uint32_t)&Cla1ProgLoadSize );

            // Again make CLA shared master
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS3, MEMCFG_LSRAMMASTER_CPU_CLA1);
            MemCfg_setLSRAMMasterSel(MEMCFG_SECT_LS4, MEMCFG_LSRAMMASTER_CPU_CLA1);
        #endif

        CLA_disableBackgroundTask(CLA1_BASE);

    #endif


}

// this is the Application's LFU entry point
// it is different from the normal Application entry point on device reset
// it is present at a fixed address in each of the banks
// this allows the other application to "call" it by branching to the fixed location that corresponds to its location in that bank
#ifdef BANK0
#pragma CODE_SECTION(c_int_lfu, "c_int_lfu_bank0");
#endif
#ifdef BANK1
#pragma CODE_SECTION(c_int_lfu, "c_int_lfu_bank1");
#endif
void c_int_lfu(void)
{

    // Set GPIO to indicate Compiler's LFU routine begins
    BUCK_HAL_setProfilingGPIO2();

    // Compiler's warm-start LFU routine
    __TI_auto_init_warm();

    // Reset GPIO to indicate Compiler's LFU routine ends
    BUCK_HAL_resetProfilingGPIO2();

    // LFU mode activated
    lfuSwitch = BUCK_APP_LFU_ENABLED;
	
	// jump to main()
	main();
}

//
// End of buck_lfu.c
//
