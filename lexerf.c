#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "lexerf.h"

size_t line_number = 1; // Setting default start point to line 1
size_t tokens_index = 0;

void print_token(Token token){
  printf("TOKEN VALUE: ");
  printf("'");
  for(int i = 0; token.value[i] != '\0'; i++){
    printf("%c", token.value[i]);
  }
  printf("'");
  printf("\nline number: %zu", token.line_num);

  switch(token.type){
    case INT:
      printf(" TOKEN TYPE: INT\n");
      break;
    case KEYWORD:
      printf(" TOKEN TYPE: KEYWORD\n");
      break;
    case SEPARATOR:
      printf(" TOKEN TYPE: SEPARATOR\n");
      break;
    case OPERATOR:
      printf(" TOKEN TYPE: OPERATOR\n");
      break;
    case IDENTIFIER:
      printf(" TOKEN TYPE: IDENTIFIER\n");
      break;
    case STRING:
      printf(" TOKEN TYPE: STRING\n");
      break;
    case COMP:
      printf(" TOKEN TYPE: COMPARATOR\n");
      break;
    case END_OF_TOKENS:
      printf(" END OF TOKENS\n");
      break;
    case BEGINNING:
      printf("BEGINNING\n");
      break;
  }
}

Token *generate_number(char *current, int *current_index){
  Token *token = malloc(sizeof(Token));
  token->line_num = line_number;
  token->type = INT;
  char *value = malloc(sizeof(char) * 8);
  int value_index = 0;
  while(isdigit((unsigned char)current[*current_index]) && current[*current_index] != '\0'){
    value[value_index] = current[*current_index];
    value_index++;
    *current_index += 1;
  }
  value[value_index] = '\0';
  token->value = value;
  return token;
}

Token *generate_keyword_or_identifier(char *current, int *current_index){
  Token *token = malloc(sizeof(Token));
  token->line_num = line_number;
  
  // INCREASED BUFFER SIZE: Allow variable names up to 31 characters
  char *keyword = malloc(sizeof(char) * 32); 
  int keyword_index = 0;
  
  // UPDATED: Allow letters (isalpha), numbers (isdigit), and underscores!
  while((isalnum((unsigned char)current[*current_index]) || current[*current_index] == '_') && current[*current_index] != '\0'){
    keyword[keyword_index] = current[*current_index];
    keyword_index++;
    *current_index += 1;
  }
  keyword[keyword_index] = '\0';
  
  if(strcmp(keyword, "exit") == 0){
    token->type = KEYWORD;
    token->value = "EXIT";
    free(keyword);
  } else if(strcmp(keyword, "int") == 0){
    token->type = KEYWORD;
    token->value = "INT";
    free(keyword);
  } else if(strcmp(keyword, "if") == 0){
    token->type = KEYWORD;
    token->value = "IF";
    free(keyword);
  } else if(strcmp(keyword, "else") == 0){ 
    token->type = KEYWORD;
    token->value = "ELSE";
    free(keyword);
  } else if(strcmp(keyword, "while") == 0){
    token->type = KEYWORD;
    token->value = "WHILE";
    free(keyword);
  } else if(strcmp(keyword, "write") == 0){
    token->type = KEYWORD;
    token->value = "WRITE";
    free(keyword);
  } else if(strcmp(keyword, "for") == 0){
    token->type = KEYWORD;
    token->value = "FOR";
    free(keyword);
  } else if(strcmp(keyword, "read") == 0){
    token->type = KEYWORD;
    token->value = "READ";
    free(keyword);
  } else if(strcmp(keyword, "read") == 0){
    token->type = KEYWORD;
    token->value = "READ";
    free(keyword);
  // --- ADDED: BREAK & CONTINUE ---
  } else if(strcmp(keyword, "break") == 0){
    token->type = KEYWORD;
    token->value = "BREAK";
    free(keyword);
  } else if(strcmp(keyword, "continue") == 0){
    token->type = KEYWORD;
    token->value = "CONTINUE";
    free(keyword);
  // -------------------------------
  } // --- ADDED: SWITCH KEYWORDS ---
  else if(strcmp(keyword, "switch") == 0){
    token->type = KEYWORD;
    token->value = "SWITCH";
    free(keyword);
  } else if(strcmp(keyword, "case") == 0){
    token->type = KEYWORD;
    token->value = "CASE";
    free(keyword);
  } else if(strcmp(keyword, "default") == 0){
    token->type = KEYWORD;
    token->value = "DEFAULT";
    free(keyword);
  // ------------------------------
  }
  // --- ADDED: FUNCTION KEYWORDS ---
  else if(strcmp(keyword, "func") == 0){
    token->type = KEYWORD;
    token->value = "FUNC";
    free(keyword);
  } else if(strcmp(keyword, "return") == 0){
    token->type = KEYWORD;
    token->value = "RETURN";
    free(keyword);
  // --------------------------------
  }
  else if(strcmp(keyword, "eq") == 0){
    token->type = COMP;
    token->value = "EQ";
    free(keyword);
  } else if(strcmp(keyword, "neq") == 0){
    token->type = COMP;
    token->value = "NEQ";
    free(keyword);
  } else if(strcmp(keyword, "less") == 0){
    token->type = COMP;
    token->value = "LESS";
    free(keyword);
  } else if(strcmp(keyword, "greater") == 0){
    token->type = COMP;
    token->value = "GREATER";
    free(keyword);
  } else {
    token->type = IDENTIFIER;
    token->value = keyword;
  }
  return token;
}

Token *generate_string_token(char *current, int *current_index){
  Token *token = malloc(sizeof(Token));
  token->line_num = line_number;
  char *value = malloc(sizeof(char) * 64);
  int value_index = 0;
  *current_index += 1;
  while(current[*current_index] != '"' && current[*current_index] != '\0'){
    value[value_index] = current[*current_index];
    value_index++;
    *current_index += 1;
  }
  value[value_index] = '\0';
  if(current[*current_index] == '"') {
    *current_index += 1;
  }
  token->type = STRING;
  token->value = value;
  return token;
}

Token *generate_separator_or_operator(char *current, int *current_index, TokenType type){
  Token *token = malloc(sizeof(Token));
  token->value = malloc(sizeof(char) * 2);
  token->value[0] = current[*current_index];
  token->value[1] = '\0';
  token->line_num = line_number;
  token->type = type;
  *current_index += 1;
  return token;
}

Token *lexer(FILE *file){
  int length;
  char *current = 0;

  fseek(file, 0, SEEK_END);
  length = ftell(file);
  fseek(file, 0, SEEK_SET);

  current = malloc(sizeof(char) * length + 1);
  size_t read_bytes = fread(current, 1, length, file);
  current[read_bytes] = '\0';

  fclose(file);

  int current_index = 0;
  int number_of_tokens = 12;
  int tokens_size = 0;
  Token *tokens = malloc(sizeof(Token) * number_of_tokens);
  tokens_index = 0;
  line_number = 1;

  while(current[current_index] != '\0'){
    if (isspace((unsigned char)current[current_index])) {
      if (current[current_index] == '\n') {
        line_number += 1;
      }
      current_index++;
      continue;
    }

    tokens_size++;
    if(tokens_size >= number_of_tokens){
      number_of_tokens *= 2;
      tokens = realloc(tokens, sizeof(Token) * number_of_tokens);
    }

    Token *token = NULL;

    if(current[current_index] == ';'){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == ','){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '('){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == ')'){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '{'){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '}'){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '['){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == ']'){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    }// --- ADDED: COLON SEPARATOR ---
    else if(current[current_index] == ':'){
      token = generate_separator_or_operator(current, &current_index, SEPARATOR);
      tokens[tokens_index++] = *token;
      free(token);
    // ------------------------------
    } 
    else if(current[current_index] == '='){
       if(current[current_index + 1] == '=') {
        token = malloc(sizeof(Token));
        token->value = malloc(3);
        strcpy(token->value, "==");
        token->line_num = line_number;
        token->type = COMP;
        current_index += 2;
        tokens[tokens_index++] = *token;
        free(token);
      } else {
        token = generate_separator_or_operator(current, &current_index, OPERATOR);
        tokens[tokens_index++] = *token;
        free(token);
      }
    } else if(current[current_index] == '!'){
      if(current[current_index + 1] == '=') {
        token = malloc(sizeof(Token));
        token->value = malloc(3);
        strcpy(token->value, "!=");
        token->line_num = line_number;
        token->type = COMP;
        current_index += 2;
        tokens[tokens_index++] = *token;
        free(token);
      } else {
        current_index++; 
      }
    } else if(current[current_index] == '<'){
      token = malloc(sizeof(Token));
      token->line_num = line_number;
      token->type = COMP;
      if(current[current_index + 1] == '=') {
        token->value = malloc(3);
        strcpy(token->value, "<=");
        current_index += 2;
      } else {
        token->value = malloc(2);
        strcpy(token->value, "<");
        current_index += 1;
      }
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '>'){
      token = malloc(sizeof(Token));
      token->line_num = line_number;
      token->type = COMP;
      if(current[current_index + 1] == '=') {
        token->value = malloc(3);
        strcpy(token->value, ">=");
        current_index += 2;
      } else {
        token->value = malloc(2);
        strcpy(token->value, ">");
        current_index += 1;
      }
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '&'){
      if(current[current_index + 1] == '&') {
        token = malloc(sizeof(Token));
        token->value = malloc(3);
        strcpy(token->value, "&&");
        token->line_num = line_number;
        token->type = OPERATOR;
        current_index += 2;
        tokens[tokens_index++] = *token;
        free(token);
      } else {
        // --- ADDED: BITWISE AND ---
        token = generate_separator_or_operator(current, &current_index, OPERATOR);
        tokens[tokens_index++] = *token;
        free(token);
      }
    } else if(current[current_index] == '|'){
      if(current[current_index + 1] == '|') {
        token = malloc(sizeof(Token));
        token->value = malloc(3);
        strcpy(token->value, "||");
        token->line_num = line_number;
        token->type = OPERATOR;
        current_index += 2;
        tokens[tokens_index++] = *token;
        free(token);
      } else {
        // --- ADDED: BITWISE OR ---
        token = generate_separator_or_operator(current, &current_index, OPERATOR);
        tokens[tokens_index++] = *token;
        free(token);
      }
    } else if(current[current_index] == '^'){
      // --- ADDED: BITWISE XOR ---
      token = generate_separator_or_operator(current, &current_index, OPERATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '+'){
      token = generate_separator_or_operator(current, &current_index, OPERATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '-'){
      token = generate_separator_or_operator(current, &current_index, OPERATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '*'){
      token = generate_separator_or_operator(current, &current_index, OPERATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '/'){
      token = generate_separator_or_operator(current, &current_index, OPERATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '%'){
      token = generate_separator_or_operator(current, &current_index, OPERATOR);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(current[current_index] == '"'){
      token = generate_string_token(current, &current_index);
      tokens[tokens_index++] = *token;
      free(token);
    } else if(isdigit((unsigned char)current[current_index])){
      token = generate_number(current, &current_index); 
      tokens[tokens_index++] = *token;
      free(token);
    } else if(isalpha((unsigned char)current[current_index])){
      token = generate_keyword_or_identifier(current, &current_index);
      tokens[tokens_index++] = *token;
      free(token);
    } else {
      current_index++;
    }
  }
  
  tokens[tokens_index].value = "";
  tokens[tokens_index].type = END_OF_TOKENS;
  tokens[tokens_index].line_num = line_number;
  
  free(current);
  return tokens;
}