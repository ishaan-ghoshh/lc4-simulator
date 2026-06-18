/*
 * trace.c: location of main() to start the simulator
 */

#include "loader.h"

int main(int argc, char** argv)
{  
    // HOW to allocate memory for your CPU:

    // 1) look in the file: LC4.h, examine the structure called: "MachineState"
    // 2) Create a local variable of type "MachineState" here in main()
    // 3) This local variable represents the entire LC4 CPU - it's registers, control signals, and all of its memory
    // 4) You can now pass a pointer to your local variable to the different functions (ex: ReadObjectFile())
    // 5) DO NOT USE malloc() or free() at all in this assignment! - you will lose points if you do

    //the filename and at least one .obj must be specified; other print error message + return -1
    if (argc < 3) {
      printf("Error: %s argument format is output_filename.txt first.obj...\n", argv[0]);
      return -1;
    }

    int i; 

    //check if obj files exist
    for (i = 2; i < argc; i++) {
      FILE* f = fopen(argv[i], "rb");
      if (f == NULL) {
        printf("Error: %s not found\n", argv[i]);
        return -1;
      }
      fclose(f);
    }

    //create local MachineState variable for CPU & reset memory for CPU
    MachineState CPU; 
    Reset(&CPU);

    //reads through the obj files & parses into memory
    for (i = 2; i < argc; i++) {
      if (ReadObjectFile(argv[i], &CPU) == -1) {
        printf("Error: parsing %s failed\n", argv[i]);
        return -1;
      }
    }

    //write memory contents to output file from argument 
    FILE* output_file = fopen(argv[1], "w");
    
    //error check for output file
    if (output_file == NULL) {
      printf("Error: could not open output file %s\n", argv[1]);
      return -1;
    }

    //repeatedly simulate one instruction at a time 
    while (CPU.PC != 0x80FF) {
      if (UpdateMachineState(&CPU, output_file) != 0) {
        fclose(output_file);
        return -1;
      }
    }
    
    //close output file and return 0
    fclose(output_file);
    return 0;
}