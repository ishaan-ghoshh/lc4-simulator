/*
 * loader.c : Defines loader functions for opening and loading object files
 */

#include "loader.h"

//arrays to check if section is .CODE or .DATA
int code[65536];
int data[65536];

/*
 * Read an object file and modify the machine state as described in the writeup
 */
int ReadObjectFile(char* filename, MachineState* CPU)
{
  //check if inputs are valid; otherwise return -1
  if (filename == NULL || CPU == NULL) {
    return -1;
  }

  //open binary object file for reading; check for null and return -1 if null 
  FILE* obj_file = fopen(filename, "rb");
  if (obj_file == NULL) {
    return -1;
  }

  //while loop to read the file 
  while(1) {
    //defines variables bit1, bit2 to read section headers and store in section
    unsigned char bit1, bit2; 
    unsigned short section;

    //variables for the section
    unsigned short address = 0;
    unsigned short n = 0; 
    int i; 

    //read bit1 and bit2 of section header
    if (fread(&bit1, 1, 1, obj_file) != 1) {
      break; //we have reached end of file 
    } 
    fread(&bit2, 1, 1, obj_file);

    //set section to high bites of bit1 and low bites of bit2
    section = bit2 + bit1 * 256; 

    //code header
    if (section == 0xCADE) {
      //read next two bits and store address
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);
      address = bit2 + 256 * bit1;

      //read the number of words 
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);
      n = bit2 + bit1 * 256;

      //read and store each instruction in memory
      for (i = 0; i < n; i++) {
        fread(&bit1, 1, 1, obj_file);
        fread(&bit2, 1, 1, obj_file);
        CPU -> memory[address + i] = bit2 + bit1 * 256;
        //store that this is in the .CODE section
        code[address + i] = 1;
      }
    } else if (section == 0xDADA) { //data header
      //read next two bits and store address
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);
      address = bit2 + 256 * bit1;

      //read the number of words 
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);
      n = bit2 + bit1 * 256;

      //read and store each instruction in memory
      for (i = 0; i < n; i++) {
        fread(&bit1, 1, 1, obj_file);
        fread(&bit2, 1, 1, obj_file);
        CPU -> memory[address + i] = bit2 + bit1 * 256;
        //store that this is in the .DATA section
        data[address + i] = 1;
      }
    } else if (section == 0xC3B7) { //symbol header
      //skip address
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);

      //skip number of words 
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);
      n = bit2 + bit1 * 256;

      //skip over the string 
      for (i = 0; i < n; i++) {
        fread(&bit1, 1, 1, obj_file);
      }
    } else if (section == 0xF17E) { //file name header 
      //skip number of characters in the file name
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);
      n = bit2 + bit1 * 256;

      //skip over the file name characters 
      for (i = 0; i < n; i++) {
        fread(&bit1, 1, 1, obj_file);
      }
    } else if (section == 0x715E) { //line number header
      //skip address
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);

      //skip lines
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);

      //skip file index
      fread(&bit1, 1, 1, obj_file);
      fread(&bit2, 1, 1, obj_file);
    } else { //unknown header; error
      fclose(obj_file);
      return -1;
    }
  }

  fclose(obj_file);
  return 0;
}
