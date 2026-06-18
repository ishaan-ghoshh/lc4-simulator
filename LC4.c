/*
 * LC4.c: Defines simulator functions for executing instructions
 */

#include "LC4.h"
#include <stdio.h>

#define INSN_OP(I) ((I) >> 12)
#define INSN_11_9(I) (((I) >> 9) & 0x7)
#define INSN_8_6(I) (((I) >> 6) & 0x7)
#define INSN_2_0(I) ((I) & 0x7)

//declares code and data arrays from loader.c
extern int code[65536];
extern int data[65536];

/*
 * Reset the machine state as Pennsim would do
 */
void Reset(MachineState* CPU)
{
  int i;

  //sets PC to default of x8200
  CPU->PC = 0x8200; 

  //reset PSR
  CPU->PSR = 0x8000;

  //clears register contents
  for (i = 0; i <= 7; i++) {
    CPU->R[i] = 0;
  }

  //clears all control signals 
  ClearSignals(CPU);

  //clears memory 
  for (i = 0; i <= 0xFFFF; i++) {
    CPU->memory[i] = 0;
    code[i] = 0;
    data[i] = 0;
  }
}


/*
 * Clear all of the control signals (set to 0)
 */
void ClearSignals(MachineState* CPU)
{
  //sets all control signals back to 0
  CPU->rsMux_CTL = 0;
  CPU->rdMux_CTL = 0;
  CPU->rtMux_CTL = 0;
  CPU->regFile_WE = 0;
  CPU->NZP_WE = 0;
  CPU->DATA_WE = 0;

  //sets all helpers to 0
  CPU->regInputVal = 0;
  CPU->NZPVal = 0;
  CPU->dmemAddr = 0;
  CPU->dmemValue = 0;
}


/*
 * This function should write out the current state of the CPU to the file output.
 */
void WriteOut(MachineState* CPU, FILE* output)
{
  int i;
  short rd;

  //print current PC
  fprintf(output, "%04X ", CPU->PC);

  //print the current instruction in binary
  unsigned int instruction = CPU->memory[CPU->PC];
  for (i = 15; i >= 0; i--) {
    fprintf(output, "%d", (instruction >> i) & 0x1);
  }
  fprintf(output, " ");

  //print register file WE
  fprintf(output, "%d ", CPU->regFile_WE);

  //if regfile WE is high, print which register is being printed & what value is being printed to register
  if (CPU->regFile_WE == 1) {
    if (CPU->rdMux_CTL == 0) {
      rd = INSN_11_9(CPU->memory[CPU->PC]); //bits 11:9 = rd
    } else {
      rd = 7;
    }
    fprintf(output, "%d %04X ", rd, CPU->regInputVal);
  } else { // if not print 0s
    fprintf(output, "0 0000 ");
  }

  //print NZP WE
  fprintf(output, "%d ", CPU->NZP_WE);

  //if NZP WE is high, print what value is being written to NZP register
  if (CPU->NZP_WE == 1) {
    fprintf(output, "%d ", CPU->NZPVal);
  } else {
    fprintf(output, "0 "); 
  }

  //print DATA WE 
  fprintf(output, "%d ", CPU->DATA_WE);

  //print data memory address & what value is being stored in memory
    fprintf(output, "%04X %04X\n", CPU->dmemAddr, CPU->dmemValue);
}


/*
 * This function should execute one LC4 datapath cycle.
 */
int UpdateMachineState(MachineState* CPU, FILE* output)
{
  //clear signals for new instruction
  ClearSignals(CPU);

  //saves current instruction
  unsigned short instruction = CPU->memory[CPU->PC];
  unsigned short opcode = INSN_OP(instruction);

  //checks if the user in data mode; if so, then error message 
  if (data[CPU->PC] == 1) {
    printf("Error: attempting to execute data section address as code\n");
    printf("line number 136\n");
    return -1;
  }

  //checks if the instruction is in the OS section of memory in user mode; if so, then error message
  if (((CPU->PSR & 0x8000) == 0) && CPU->PC >= 0x8000) {
    printf("Error: attempting to access an address or instruction in the OS section of memory when the processor is in user mode\n");
    printf("line number 143\n");
  }

  switch(opcode){
    case 0x0: //Branch operations
      BranchOp(CPU, output);
      break;
    case 0x1: //Arithmetic operations
      ArithmeticOp(CPU, output);
      break;
    case 0x2: //Comparative operations
      ComparativeOp(CPU, output);
      break;
    case 0x4: //JSR operations
      JSROp(CPU, output);
      break;
    case 0x5: //Logical operations
    LogicalOp(CPU, output);
    break;
    case 0x6: { //LDR 
      //set rd, rs, and immedidate 
      short rd = INSN_11_9(instruction);
      short rs = INSN_8_6(instruction);
      short immediate = instruction & 0x3F;

      //if immediate has signed bit1, pad with 1s 
      if (immediate & 0x20) {
        immediate = immediate | 0xFFC0;
      }

      //set signals 
      CPU->regFile_WE = 1; 
      CPU->NZP_WE = 1;

      //address for storage
      short address = CPU->R[rs] + immediate; 

      //error checks
      if (code[(unsigned short) address] == 1) {
        printf("Error: attempting to read or write a section address as data\n");
        printf("line number 181\n");
        return -1;
      }

      if (((CPU->PSR & 0x8000) == 0) && (unsigned short)address >= 0x8000) {
        printf("Error: attempting to access an address or instruction in the OS section of memory when the processor is in user mode\n");
        printf("line number 186\n");
        return -1;
      }


      //set Rd = dmem[Rs + sext(imm6)]
      CPU->R[rd] = CPU->memory[(unsigned short) address];

      //update helpers for printing 
      CPU->regInputVal = CPU->R[rd];
      CPU->dmemAddr = (unsigned short)address;
      CPU->dmemValue = CPU->memory[CPU->dmemAddr];
      
      //set NZP
      SetNZP(CPU, CPU->R[rd]);

      //print to output
      WriteOut(CPU, output);

      //increment PC
      CPU->PC = CPU->PC + 1;

      break;
    }
    case 0x7: { //STR 
      //set rt, rs, and immedidate 
      short rt = INSN_11_9(instruction);
      short rs = INSN_8_6(instruction);
      short immediate = instruction & 0x3F;
      
      //if immediate has signed bit 1, pad with 1s 
      if (immediate & 0x20) {
        immediate = immediate | 0xFFC0;
      }

      //set signals 
      CPU->DATA_WE = 1;
      CPU->rtMux_CTL = 1;

      //set address for storage
      short address = CPU->R[rs] + immediate;

      //error checks
      if (code[(unsigned short)address] == 1) {
        printf("Error: attempting to read or write a section address as data\n");
        return -1;
      }

      if (((CPU->PSR & 0x8000) == 0) && (unsigned short)address >= 0x8000) {
        printf("Error: attempting to access an address or instruction in the OS section of memory when the processor is in user mode\n");
        return -1;
      }


      //set dmem[Rs + sext(imm6)] = Rt
      CPU->memory[(unsigned short) address] = CPU->R[rt];

      //update helpers for printing 
      CPU->dmemAddr = address;
      CPU->dmemValue = CPU->R[rt];
      
      //print to output 
      WriteOut(CPU, output);

      //increment PC
      CPU->PC = CPU->PC + 1;

      break;
    }
    case 0x8: { //RTI
      //print to output
      WriteOut(CPU, output);
      //PC = R7
      CPU->PC = CPU->R[7];
      //PSR[15] = 0
      CPU->PSR = CPU->PSR & 0x7FFF;
      break;
    }
    case 0x9: { //CONST
      //sets rd and immediate (imm9)
      short rd = INSN_11_9(instruction);
      short immediate = instruction & 0x01FF;

      //if immediate has signed bit 1, pad with 1s 
      if (immediate & 0x0100) {
        immediate = immediate | 0xFE00;
      }

      //Rd = sext(imm9)
      CPU->R[rd] = immediate;

      //set signals
      CPU->regFile_WE = 1;
      CPU->NZP_WE = 1;

      //set helpers
      CPU->regInputVal = CPU->R[rd];

      //set NZP
      SetNZP(CPU, CPU->R[rd]);

      //print to output 
      WriteOut(CPU, output);

      //increment PC
      CPU->PC = CPU->PC + 1;

      break;
    }
    case 0xA: //Shift/Mod operations
      ShiftModOp(CPU, output);
      break;
    case 0xC: //Jump operations
      JumpOp(CPU, output);
      break;
    case 0xD: { //HICONST
      //sets rd and immediate (imm9)
      short rd = INSN_11_9(instruction);
      unsigned short immediate = instruction & 0xFF;
      unsigned short val =(CPU->R[rd] & 0xFF) |(immediate << 8);

      //Rd = (Rd & 0xFF) | (uimm8) << 8
      CPU->R[rd] = val;

      //set signals
      CPU->regFile_WE = 1;
      CPU->NZP_WE = 1;

      //set helpers
      CPU->regInputVal = CPU->R[rd];

      //set NZP
      SetNZP(CPU, CPU->R[rd]);

      //print to output 
      WriteOut(CPU, output);

      //increment PC
      CPU->PC = CPU->PC + 1;

      break;
    }
    case 0xF: { //TRAP
      //R7 = PC + 1
      CPU->R[7] = CPU->PC + 1;

      //set signals and helpers
      CPU->rdMux_CTL = 1;
      CPU->regFile_WE = 1;
      CPU->regInputVal = CPU->R[7];
      CPU->NZP_WE = 1; 

      //sets NZP
      SetNZP(CPU, CPU->R[7]);

      //print to output
      WriteOut(CPU, output);

      //PC = 0x8000 | UIMM8
      CPU->PC = 0x8000 | (instruction & 0xFF);

      //PSR[15] = 1
      CPU->PSR = CPU->PSR | 0x8000;
      
      break;
    }
    default: //invalid opcode
      return 1;
  }
    return 0;
  }


//////////////// PARSING HELPER FUNCTIONS ///////////////////////////



/*
 * Parses rest of branch operation and updates state of machine.
 */
void BranchOp(MachineState* CPU, FILE* output)
{
  //saves current instruction
  unsigned short instruction = CPU->memory[CPU->PC];
  
  //saves subopcode
  short subopcode = INSN_11_9(instruction);

  //saves offset to add incase NZP is match 
  short offset = instruction & 0x01FF;
  if (offset & 0x0100) { //if signed bit is 1, pad the number with 1s
    offset = offset | 0xFE00;
  }

  //print to output file
  WriteOut(CPU, output);

  if (subopcode == 0) { //NOP instruction
    CPU->PC = CPU->PC + 1;
  } else { //branch instruction
    if (subopcode & (CPU->PSR & 0x7)) {  //checks if the subopcode matches the current NZP
      CPU->PC = CPU->PC + offset; //if so, add the offset 
    } 
  CPU->PC = CPU->PC + 1; //PC = PC + 1 regardless
  } 
}

/*
 * Parses rest of arithmetic operation and prints out.
 */
void ArithmeticOp(MachineState* CPU, FILE* output)
{
  //saves current instruction
  unsigned short instruction = CPU->memory[CPU->PC];
  
  // finds, rd, rs, (rt, if necessary)
  short rd = INSN_11_9(instruction);
  short rs = INSN_8_6(instruction);
  short rt = INSN_2_0(instruction);

  //set control signals for arithmetic operation 
  CPU->regFile_WE = 1;
  CPU->NZP_WE = 1; 

  short immediate = ((instruction >> 5) & 0x1);
  short result;

  if (immediate) { //ADD immediate
    //extract last 5 bits for num being added to rs
    short num = instruction & 0x1F;
    if (num & 0x10) { //check if num is negative & if so, add 1s to the beginning 
      num = num | 0xFFE0;
    }
    result = (short)CPU->R[rs] + num;
  } else { //if not an immediate instruction, set result 
    short subopcode = (instruction >> 3) & 0x3;
    if (subopcode == 0x0) { //ADD
      result = (short)CPU->R[rs] + (short)CPU->R[rt];
    } else if (subopcode == 0x1) { //MUL
      result = (short)CPU->R[rs] * (short)CPU->R[rt];
    } else if (subopcode == 0x2) { //SUB
      result = (short)CPU->R[rs] - (short)CPU->R[rt];
    } else { //DIV
      result = (short)CPU->R[rs] / (short)CPU->R[rt];
    }
  }
  //store the result in the destination register rd 
  CPU->R[rd] = result; 

  //save result to regInputVal
  CPU->regInputVal = result;
  
  //set NZP based on result
  SetNZP(CPU, result); 
  
  //print to output file
  WriteOut(CPU, output);

  //increment PC
  CPU->PC = CPU->PC + 1;
}

/*
 * Parses rest of comparative operation and prints out.
 */
void ComparativeOp(MachineState* CPU, FILE* output)
{
  //save current instruction
  unsigned short instruction = CPU->memory[CPU->PC];

  //save rs, rt 
  short rs = INSN_11_9(instruction);
  short rt = INSN_2_0(instruction);

  //set signals 
  CPU->NZP_WE = 1;
  CPU->rsMux_CTL = 2;

  //find subopcode and save it 
  short subopcode = (instruction >> 7) & 0x3;
  
  //save immediate if needed
  short immediate = instruction & 0x7F;

  if (subopcode == 0x0) { //CMP
    SetNZP(CPU, ((short)CPU->R[rs] - (short)CPU->R[rt])); //compute sign(Rs-Rt) and set NZP
  } else if (subopcode == 0x1) { //CMPU
    if (CPU->R[rs] < CPU->R[rt]) { //set NZP based rs & rt
      SetNZP(CPU, -1);
    } else if (CPU->R[rs] == CPU->R[rt]) {
      SetNZP(CPU, 0);
    } else {
      SetNZP(CPU, 1);
    }
  } else if (subopcode == 0x2) { //CMPI
    //check if immediate is negative; if so, pad with 1s
    if (immediate & 0x040) {
      immediate = immediate | 0xFF80;
    }

    //set NZPs with the signed difference
    SetNZP(CPU, ((short)CPU->R[rs] - immediate));
  } else { //CMPIU
    if (CPU->R[rs] < immediate) { //set NZP based rs & immediate
      SetNZP(CPU, -1);
    } else if (CPU->R[rs] == immediate) {
      SetNZP(CPU, 0);
    } else {
      SetNZP(CPU, 1);
    }
  }

  //print to output file
  WriteOut(CPU, output);

  //increment PC
  CPU->PC = CPU->PC + 1;
}

/*
 * Parses rest of logical operation and prints out.
 */
void LogicalOp(MachineState* CPU, FILE* output)
{
  //saves current instruction
  unsigned short instruction = CPU->memory[CPU->PC];
  
  // finds, rd, rs, (rt, if necessary)
  short rd = INSN_11_9(instruction);
  short rs = INSN_8_6(instruction);
  short rt = INSN_2_0(instruction);

  //set control signals for logical operation 
  CPU->regFile_WE = 1;
  CPU->NZP_WE = 1; 

  short immediate = ((instruction >> 5) & 0x1);
  short result;

  if (immediate) { //AND immediate
    //extract last 5 bits for num being added to rs
    short num = instruction & 0x1F;
    if (num & 0x10) { //check if num is negative & if so, pad 1s to the beginning 
      num = num | 0xFFE0;
    }
    result = (short)CPU->R[rs] & num;
  } else { //if not an immediate instruction  
    short subopcode = (instruction >> 3) & 0x3;
    if (subopcode == 0x0) { //AND
      result = CPU->R[rs] & CPU->R[rt];
    } else if (subopcode == 0x1) { //NOT
      result = ~(CPU->R[rs]);
    } else if (subopcode == 0x2) { //OR
      result = CPU->R[rs] | CPU->R[rt];
    } else { //XOR
      result = CPU->R[rs] ^ CPU->R[rt];
    }
  }

  //store the result in the destination register rd 
  CPU->R[rd] = result; 

  //save result to regInputVal
  CPU->regInputVal = result;
  
  //set NZP based on result
  SetNZP(CPU, result);  

  //print to output file
  WriteOut(CPU, output);

  //increment PC
  CPU->PC = CPU->PC + 1;
}

/*
 * Parses rest of jump operation and prints out.
 */
void JumpOp(MachineState* CPU, FILE* output)
{   
  //saves instruction
  unsigned short instruction = CPU->memory[CPU->PC];

  //determines if JSRR or JSR
  short bit = (instruction >> 11) & 0x1; 

  //print to output file
  WriteOut(CPU, output);

  if (bit == 1) { //JMP
    //isolate offset from bit 
    short offset = instruction & 0x07FF;

    //pad 1s if leading bit of offset is negative 
    if (offset & 0x0400) {
      offset = offset | 0xF800;
    }

    //PC = PC + 1 + offset
    CPU->PC = CPU->PC + 1 + offset;
  } else { //JMPR
    //Pc = Rs
    CPU->PC = CPU->R[INSN_8_6(instruction)];
  }
}

/*
 * Parses rest of JSR operation and prints out.
 */
void JSROp(MachineState* CPU, FILE* output)
{
  //saves instruction
  unsigned short instruction = CPU->memory[CPU->PC];

  //determines if JSRR or JSR
  short bit = (instruction >> 11) & 0x1; 

  //save old Rs
  unsigned short rs = CPU->R[INSN_8_6(instruction)];
  
  //set signals/fields common to JSR/JSRR
  CPU->regFile_WE = 1;
  CPU->regInputVal = CPU->PC + 1;
  CPU->rdMux_CTL = 1; //rd = 0x07 (R7)
  CPU->R[7] = CPU->PC + 1; //R7 = PC + 1

  //set NZP
  CPU->NZP_WE = 1;
  SetNZP(CPU, CPU->R[7]);

  //print to output file
  WriteOut(CPU, output);

  if (bit == 1) { //JSR
    //PC = (PC & 0x8000) | (IMM11 << 4 offset to <Label>)
    CPU->PC = (CPU->PC & 0x8000) | ((instruction & 0x07FF) << 4);
  } else { //JSRR
    //Pc = Rs
    CPU->PC = rs;
  } 
}

/*
 * Parses rest of shift/mod operations and prints out.
 */
void ShiftModOp(MachineState* CPU, FILE* output)
{
  //saves current instruction
  unsigned short instruction = CPU->memory[CPU->PC];
  
  // finds, rd, rs, (rt, if necessary)
  short rd = INSN_11_9(instruction);
  short rs = INSN_8_6(instruction);
  short rt = INSN_2_0(instruction);

  //set control signals for shift/mod operation 
  CPU->regFile_WE = 1;
  CPU->NZP_WE = 1; 

  //saves subopcode
  short subopcode = (instruction >> 4) & 0x3;
  short immediate = instruction & 0xF;
  short result;

  if (subopcode == 0x0) { //SLL
    result = CPU->R[rs] << immediate;
  } else if (subopcode == 0x1) { //SRA
    result = ((short)CPU->R[rs]) >> immediate;
  } else if (subopcode == 0x2) { //SRL
    result = CPU->R[rs] >> immediate;
  } else { //MOD
    result = ((short)CPU->R[rs]) % ((short)CPU->R[rt]);
  }

  //store the result in the destination register rd 
  CPU->R[rd] = result; 

  //save result to regInputVal
  CPU->regInputVal = result;
  
  //set NZP based on result
  SetNZP(CPU, result);  

  //print to output file
  WriteOut(CPU, output);

  //increment PC
  CPU->PC = CPU->PC + 1;
}

/*
 * Set the NZP bits in the PSR.
 */
void SetNZP(MachineState* CPU, short result)
{
  //clears last 3 bits in the PSR, which is the NZP
  CPU->PSR = CPU->PSR & 0xFFF8; 

  //if negative, set last three bits to 100
  if (result < 0) {
    CPU->PSR = CPU->PSR | 0x4;
    CPU->NZPVal = 4;
  } else if (result == 0) { //if zero, set last three bits to 010 
    CPU->PSR = CPU->PSR | 0x2;
    CPU->NZPVal = 2; 
  } else { //if positive, set last three bits to 001
    CPU->PSR = CPU->PSR | 0x1; 
    CPU->NZPVal = 1;
  }
}
