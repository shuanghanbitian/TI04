;******************************************************************************
;* __TI_init_stack
;*
;******************************************************************************
;****************************************************************************
;* init_stack.asm
;*
;* THIS MODULE PROVIDES A FUNCTION TO INITIALIZE THE STACK FOR C28x DEVICES
;*   - __TI_init_stack
;*
;* THIS MODULE PERFORMS THE FOLLOWING ACTIONS:
;*   - ALLOCATES THE STACK AND INITIALIZES THE STACK POINTER

;* THIS MODULE DEFINES THE FOLLOWING GLOBAL SYMBOLS:
;*   - __stack     STACK MEMORY AREA
;*
;****************************************************************************
;//###########################################################################
;// $TI Release: TIDM_02011 v2.00.02.00 $
;// $Release Date: Tue Aug 26 14:08:29 CDT 2025 $
;// $Copyright:
;// Copyright (C) 2020 Texas Instruments Incorporated - http://www.ti.com/
;//
;// Redistribution and use in source and binary forms, with or without 
;// modification, are permitted provided that the following conditions 
;// are met:
;// 
;//   Redistributions of source code must retain the above copyright 
;//   notice, this list of conditions and the following disclaimer.
;// 
;//   Redistributions in binary form must reproduce the above copyright
;//   notice, this list of conditions and the following disclaimer in the 
;//   documentation and/or other materials provided with the   
;//   distribution.
;// 
;//   Neither the name of Texas Instruments Incorporated nor the names of
;//   its contributors may be used to endorse or promote products derived
;//   from this software without specific prior written permission.
;// 
;// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS 
;// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT 
;// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
;// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT 
;// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, 
;// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT 
;// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
;// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
;// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT 
;// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE 
;// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
;// $
;//###########################################################################

    .global __TI_init_stack
    ;.global  __stack
****************************************************************************
* Declare the stack.  Size is determined by the linker option -stack.  The *
* default value is 1K words.                                               *
****************************************************************************
__stack:    .usect  ".stack",0

__TI_init_stack: .asmfunc stack_usage(0)
****************************************************************************
*  INITIALIZE STACK POINTER.                                               *
****************************************************************************
    MOV     SP,#__stack
    LRETR
    .endasmfunc
