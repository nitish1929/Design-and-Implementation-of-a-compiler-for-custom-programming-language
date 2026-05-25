#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include "lexerf.h"
#include "parserf.h"
#include "codegeneratorf.h"

int main(int argc, char *argv[]){
  if(argc != 3){
    printf("Error: correct syntax: %s <filename.unn> <output_filename>\n", argv[0]);
    exit(1);
  }
  
  // Allocate plenty of space to prevent buffer overflows from long filenames
  char *output_filename = malloc(sizeof(char) * 256);
  sprintf(output_filename, "%s.asm", argv[2]);

  FILE *file;
  file = fopen(argv[1], "r");

  if(!file){
    printf("ERROR: File not found\n");
    exit(1);
  }
  Token *tokens = lexer(file);

  Node *test = parser(tokens);
  
  // Pass the actual dynamically created output filename instead of a hardcoded string
  generate_code(test, output_filename);
  
  FILE *assembly_file = fopen(output_filename, "r");
  if(!assembly_file){
    printf("ERROR: Could not open generated assembly file\n");
    exit(1);
  }
  fclose(assembly_file);

  char *nasm = malloc(sizeof(char) * 512);
  char *gcc = malloc(sizeof(char) * 512);
  
  // Fixed: Added correct %s specifiers to parse the arguments into the system strings properly
  sprintf(nasm, "nasm -f elf64 %s -o %s.o", output_filename, argv[2]);
  sprintf(gcc, "gcc %s.o -o %s -lc -no-pie", argv[2], argv[2]);
  
  system(nasm);
  system(gcc);
  
  // Clean up allocations
  free(output_filename);
  free(nasm);
  free(gcc);
  
  printf("FINISHED\n");
  return 0;
}