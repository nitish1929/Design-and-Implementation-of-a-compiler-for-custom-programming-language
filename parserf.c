#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "lexerf.h"

#define MAX_CURLY_STACK_LENGTH 64

typedef struct Node {
  char *value;
  TokenType type;
  struct Node *right;
  struct Node *left;
} Node;

typedef struct {
  Node *content[MAX_CURLY_STACK_LENGTH];
  int top;
} curly_stack;

Node *peek_curly(curly_stack *stack){ return stack->content[stack->top]; }
void push_curly(curly_stack *stack, Node *element){ stack->top++; stack->content[stack->top] = element; }
Node *pop_curly(curly_stack *stack){ Node *result = stack->content[stack->top]; stack->top--; return result; }

void print_tree(Node *node, int indent, char *identifier){
  if(node == NULL) return;
  for(int i = 0; i < indent; i++) printf(" ");
  printf("%s -> ", identifier);
  for(size_t i = 0; node->value[i] != '\0'; i++) printf("%c", node->value[i]);
  printf("\n");
  print_tree(node->left, indent + 1, "left");
  print_tree(node->right, indent + 1, "right");
}

Node *init_node(Node *node, char *value, TokenType type){
  if(node == NULL) node = malloc(sizeof(Node));
  node->type = (int)type;
  node->value = value;
  node->left = NULL;
  node->right = NULL;
  return node;
}

void print_error(char *error_type, size_t line_number){
  printf("ERROR: %s on line number: %zu\n", error_type, line_number);
  exit(1);
}

void handle_token_errors(char *error_text, Token *current_token, TokenType type){
  if(current_token->type == END_OF_TOKENS || current_token->type != type) print_error(error_text, current_token->line_num);
}

Node *parse_math_expr(Token **curr_tok) {
    Token *start = *curr_tok;
    Node *expr_root = init_node(NULL, start->value, start->type);
    (*curr_tok)++;

    if (expr_root->type == IDENTIFIER && strcmp((*curr_tok)->value, "[") == 0) {
        (*curr_tok)++; 
        Node *index_node = parse_math_expr(curr_tok); 
        expr_root->right = index_node;
        if (strcmp((*curr_tok)->value, "]") != 0) print_error("Expected ]", (*curr_tok)->line_num);
        (*curr_tok)++; 
    }
    else if (expr_root->type == IDENTIFIER && strcmp((*curr_tok)->value, "(") == 0) {
        (*curr_tok)++;
        Node *call_node = init_node(NULL, "CALL", KEYWORD);
        call_node->left = init_node(NULL, expr_root->value, IDENTIFIER); 
        
        Node *curr_arg = call_node;
        while (strcmp((*curr_tok)->value, ")") != 0) {
            Node *arg_wrapper = init_node(NULL, "ARG", KEYWORD);
            Node *arg_expr = parse_math_expr(curr_tok);
            arg_wrapper->left = arg_expr;
            
            curr_arg->right = arg_wrapper;
            curr_arg = arg_wrapper;
            
            if (strcmp((*curr_tok)->value, ",") == 0) (*curr_tok)++;
            else if (strcmp((*curr_tok)->value, ")") != 0) print_error("Expected , or ) in function call", (*curr_tok)->line_num);
        }
        (*curr_tok)++; 
        expr_root = call_node;
    }

    while ((*curr_tok)->type == OPERATOR && (*curr_tok)->type != COMP &&
           strcmp((*curr_tok)->value, "&&") != 0 && strcmp((*curr_tok)->value, "||") != 0 &&
           strcmp((*curr_tok)->value, "=") != 0 && strcmp((*curr_tok)->value, ")") != 0 && strcmp((*curr_tok)->value, ";") != 0 && strcmp((*curr_tok)->value, ",") != 0) {

        Node *oper_node = init_node(NULL, (*curr_tok)->value, OPERATOR);
        oper_node->left = expr_root; 

        (*curr_tok)++;
        if ((*curr_tok)->type == INT || (*curr_tok)->type == IDENTIFIER) {
            Node *right_node = init_node(NULL, (*curr_tok)->value, (*curr_tok)->type);
            (*curr_tok)++;
            
            if (right_node->type == IDENTIFIER && strcmp((*curr_tok)->value, "[") == 0) {
                (*curr_tok)++; 
                Node *index_node = parse_math_expr(curr_tok);
                right_node->right = index_node;
                if (strcmp((*curr_tok)->value, "]") != 0) print_error("Expected ]", (*curr_tok)->line_num);
                (*curr_tok)++; 
            }
            else if (right_node->type == IDENTIFIER && strcmp((*curr_tok)->value, "(") == 0) {
                (*curr_tok)++;
                Node *call_node = init_node(NULL, "CALL", KEYWORD);
                call_node->left = init_node(NULL, right_node->value, IDENTIFIER); 
                
                Node *curr_arg = call_node;
                while (strcmp((*curr_tok)->value, ")") != 0) {
                    Node *arg_wrapper = init_node(NULL, "ARG", KEYWORD);
                    Node *arg_expr = parse_math_expr(curr_tok);
                    arg_wrapper->left = arg_expr;
                    
                    curr_arg->right = arg_wrapper;
                    curr_arg = arg_wrapper;
                    
                    if (strcmp((*curr_tok)->value, ",") == 0) (*curr_tok)++;
                }
                (*curr_tok)++; 
                right_node = call_node;
            }

            oper_node->right = right_node;
        } else {
            print_error("Expected INT or IDENTIFIER in math expression", (*curr_tok)->line_num);
        }
        expr_root = oper_node; 
    }
    return expr_root;
}

Node *create_function_declaration(Token *current_token, Node *current) {
    Node *func_node = init_node(NULL, current_token->value, KEYWORD);
    current->left = func_node;
    current_token++;

    handle_token_errors("Expected function name", current_token, IDENTIFIER);
    Node *name_node = init_node(NULL, current_token->value, IDENTIFIER);
    func_node->left = name_node;
    current_token++;

    handle_token_errors("Expected (", current_token, SEPARATOR);
    current_token++;

    Node *curr_param = name_node;
    while (strcmp(current_token->value, ")") != 0) {
        if (strcmp(current_token->value, "int") != 0 && strcmp(current_token->value, "INT") != 0) {
            print_error("Expected INT parameter type", current_token->line_num);
        }
        current_token++;
        
        handle_token_errors("Expected parameter name", current_token, IDENTIFIER);
        Node *param_node = init_node(NULL, current_token->value, IDENTIFIER);
        curr_param->right = param_node;
        curr_param = param_node;
        current_token++;

        if (strcmp(current_token->value, ",") == 0) current_token++;
    }
    
    return name_node; 
}

Node *create_return_statement(Token *current_token, Node *current) {
    Node *ret_node = init_node(NULL, current_token->value, KEYWORD);
    current->left = ret_node;
    current_token++;

    if (strcmp(current_token->value, ";") != 0) {
        Node *expr = parse_math_expr(&current_token);
        ret_node->left = expr;
    }
    
    handle_token_errors("Expected ;", current_token, SEPARATOR);
    Node *semi_node = init_node(NULL, current_token->value, SEPARATOR);
    ret_node->right = semi_node;
    
    return semi_node;
}

Node *create_switch_statement(Token *current_token, Node *current){
  Node *switch_node = init_node(NULL, current_token->value, KEYWORD);
  current->left = switch_node;
  current_token++;

  handle_token_errors("Expected (", current_token, SEPARATOR);
  Node *open_paren_node = init_node(NULL, current_token->value, SEPARATOR);
  switch_node->left = open_paren_node;
  current_token++;

  Node *expr = parse_math_expr(&current_token);
  open_paren_node->left = expr;

  handle_token_errors("Expected )", current_token, SEPARATOR);
  Node *close_paren_node = init_node(NULL, current_token->value, SEPARATOR);
  open_paren_node->right = close_paren_node;

  current = close_paren_node;
  return current;
}

Node *create_case_statement(Token *current_token, Node *current){
  Node *case_node = init_node(NULL, current_token->value, KEYWORD);
  current->left = case_node;
  current_token++;

  Node *expr = parse_math_expr(&current_token);
  case_node->left = expr;

  if (strcmp(current_token->value, ":") != 0) print_error("Expected :", current_token->line_num);
  Node *colon_node = init_node(NULL, ":", SEPARATOR);
  case_node->right = colon_node;
  
  current = colon_node;
  return current;
}

Node *create_default_statement(Token *current_token, Node *current){
  Node *default_node = init_node(NULL, current_token->value, KEYWORD);
  current->left = default_node;
  current_token++;

  if (strcmp(current_token->value, ":") != 0) print_error("Expected :", current_token->line_num);
  Node *colon_node = init_node(NULL, ":", SEPARATOR);
  default_node->right = colon_node;

  current = colon_node;
  return current;
}

Node *create_if_statement(Token *current_token, Node *current){
  Node *if_node = init_node(NULL, current_token->value, current_token->type);
  current->left = if_node;
  current = if_node;
  current_token++;

  handle_token_errors("Expected (", current_token, SEPARATOR);
  Node *open_paren_node = init_node(NULL, current_token->value, SEPARATOR);
  current->left = open_paren_node;
  current = open_paren_node;
  current_token++;

  Node *root_cond = NULL;
  Node *last_logic = NULL;

  while(1) {
      if(current_token->type != IDENTIFIER && current_token->type != INT && strcmp(current_token->value, "CALL") != 0) print_error("Expected Identifier or INT in condition", current_token->line_num);
      Node *left_expr = parse_math_expr(&current_token);

      if(current_token->type != COMP) print_error("Expected Comparison Operator", current_token->line_num);
      
      Node *comp_node = init_node(NULL, current_token->value, current_token->type);
      comp_node->left = left_expr;
      current_token++; 

      Node *right_expr = parse_math_expr(&current_token);
      comp_node->right = right_expr;

      if (root_cond == NULL) root_cond = comp_node;
      else last_logic->right = comp_node;

      if (current_token->type == OPERATOR && (strcmp(current_token->value, "&&") == 0 || strcmp(current_token->value, "||") == 0)) {
          Node *logic_node = init_node(NULL, current_token->value, current_token->type);
          logic_node->left = root_cond; 
          root_cond = logic_node;
          last_logic = logic_node;
          current_token++; 
      } else break; 
  }

  open_paren_node->left = root_cond;
  while(current_token->type != SEPARATOR && strcmp(current_token->value, ")") != 0) current_token++;

  Node *close_paren_node = init_node(NULL, ")", SEPARATOR);
  open_paren_node->right = close_paren_node;
  current = close_paren_node;
  return current;
}

Node *handle_exit_syscall(Node *root, Token *current_token, Node *current){
    (void)root; 
    Node *exit_node = init_node(NULL, current_token->value, KEYWORD);
    current->left = exit_node;
    current = exit_node;
    current_token++;
    
    handle_token_errors("Expected (", current_token, SEPARATOR);
    Node *open_paren_node = init_node(NULL, current_token->value, SEPARATOR);
    current->left = open_paren_node;
    current_token++;

    Node *expr = parse_math_expr(&current_token);
    current->left->left = expr;

    handle_token_errors("Expected )", current_token, SEPARATOR);
    Node *close_paren_node = init_node(NULL, current_token->value, SEPARATOR);
    current->left->right = close_paren_node;
    current_token++;
    
    handle_token_errors("Expected ;", current_token, SEPARATOR);
    Node *semi_node = init_node(NULL, current_token->value, SEPARATOR);
    exit_node->right = semi_node; 
    current = semi_node;
    return current;
}

Node *create_variable_reusage(Token *current_token, Node *current){
  Node *main_identifier_node = init_node(NULL, current_token->value, IDENTIFIER);
  current->left = main_identifier_node;
  current_token++;

  Node *index_expr = NULL;
  if (strcmp(current_token->value, "[") == 0) {
      current_token++;
      index_expr = parse_math_expr(&current_token); 
      if (strcmp(current_token->value, "]") != 0) print_error("Expected ]", current_token->line_num);
      current_token++;
  }

  // Standalone function calls (e.g., "add(5, 3);")
  if (strcmp(current_token->value, "(") == 0) { 
      current_token--;
      Node *expr = parse_math_expr(&current_token);
      current->left = expr;
      if(strcmp(current_token->value, ";") == 0){
        Node *semi_node = init_node(NULL, current_token->value, SEPARATOR);
        expr->right = semi_node; 
        return semi_node;
      }
      return expr;
  }

  handle_token_errors("Invalid syntax after identifier", current_token, OPERATOR);
  if (strcmp(current_token->value, "=") != 0) print_error("Invalid Variable Syntax on =", current_token->line_num);

  Node *equals_node = init_node(NULL, current_token->value, OPERATOR);
  main_identifier_node->left = equals_node;
  equals_node->right = index_expr; 
  current_token++;

  Node *expr = parse_math_expr(&current_token);
  equals_node->left = expr;

  handle_token_errors("Invalid Syntax After Expression", current_token, SEPARATOR);

  if(strcmp(current_token->value, ";") == 0 || strcmp(current_token->value, ")") == 0){
    Node *semi_node = init_node(NULL, current_token->value, SEPARATOR);
    main_identifier_node->right = semi_node; 
    current = semi_node;
  }
  return current;
}

Node *create_variables(Token *current_token, Node *current){
  Node *var_node = init_node(NULL, current_token->value, KEYWORD);
  current->left = var_node;
  current_token++;
  
  handle_token_errors("Invalid syntax after INT", current_token, IDENTIFIER);
  
  Node *identifier_node = init_node(NULL, current_token->value, IDENTIFIER);
  var_node->left = identifier_node;
  current_token++;

  if (strcmp(current_token->value, "[") == 0) {
      current_token++;
      if (current_token->type != INT && current_token->type != IDENTIFIER) print_error("Expected Array Size", current_token->line_num);
      Node *size_node = init_node(NULL, current_token->value, current_token->type);
      identifier_node->right = size_node; 
      current_token++;
      if (strcmp(current_token->value, "]") != 0) print_error("Expected ]", current_token->line_num);
      current_token++;
  } else if (strcmp(current_token->value, "=") == 0) {
      Node *equals_node = init_node(NULL, current_token->value, OPERATOR);
      identifier_node->left = equals_node;
      current_token++;
      Node *expr = parse_math_expr(&current_token);
      equals_node->left = expr;
  }

  handle_token_errors("Invalid Syntax After Expression", current_token, SEPARATOR);
  if(strcmp(current_token->value, ";") == 0){
    Node *semi_node = init_node(NULL, current_token->value, SEPARATOR);
    var_node->right = semi_node;
    current = semi_node;
  }
  return current;
}

Node *handle_write_node(Token *current_token, Node *current){
  Node *write_node = init_node(NULL, current_token->value, current_token->type);
  current->left = write_node;
  current_token++;

  handle_token_errors("ERROR: Expected (", current_token, SEPARATOR);
  current_token++;

  Node *string_node = init_node(NULL, current_token->value, current_token->type);
  write_node->left = string_node;
  current_token++;

  if (string_node->type == IDENTIFIER && strcmp(current_token->value, "[") == 0) {
      current_token++;
      Node *idx = parse_math_expr(&current_token);
      string_node->right = idx;
      if (strcmp(current_token->value, "]") != 0) print_error("Expected ]", current_token->line_num);
      current_token++;
  }

  handle_token_errors("ERROR: Expected ,", current_token, SEPARATOR);
  current_token++;

  if(current_token->type == IDENTIFIER && (current_token+1)->type == SEPARATOR && strcmp((current_token+1)->value, "(") == 0) {
      Node *expr = parse_math_expr(&current_token);
      string_node->left = expr;
  } else {
      Node *number_node = init_node(NULL, current_token->value, current_token->type);
      string_node->left = number_node; 
      current_token++;
  }

  handle_token_errors("ERROR: Expected )", current_token, SEPARATOR);
  current_token++;
  if(strcmp(current_token->value, ";") != 0) print_error("ERROR: Expected ;", current_token->line_num);

  Node *semi_node = init_node(NULL, current_token->value, current_token->type);
  write_node->right = semi_node; 
  current = semi_node;
  return current;
}

Node *handle_read_node(Token *current_token, Node *current){
  Node *read_node = init_node(NULL, current_token->value, current_token->type);
  current->left = read_node;
  current_token++;
  
  handle_token_errors("ERROR: Expected (", current_token, SEPARATOR);
  current_token++;
  if(current_token->type != IDENTIFIER) print_error("ERROR: Expected Identifier", current_token->line_num);

  Node *string_node = init_node(NULL, current_token->value, current_token->type);
  read_node->left = string_node;
  current_token++;

  if (strcmp(current_token->value, "[") == 0) {
      current_token++;
      Node *idx = parse_math_expr(&current_token);
      string_node->right = idx;
      if (strcmp(current_token->value, "]") != 0) print_error("Expected ]", current_token->line_num);
      current_token++;
  }

  handle_token_errors("ERROR: Expected )", current_token, SEPARATOR);
  current_token++;
  if(strcmp(current_token->value, ";") != 0) print_error("ERROR: Expected ;", current_token->line_num);

  Node *semi_node = init_node(NULL, current_token->value, current_token->type);
  read_node->right = semi_node; 
  current = semi_node;
  return current;
}

Node *parser(Token *tokens){
  Token *current_token = &tokens[0];
  Node *root = init_node(NULL, "PROGRAM", BEGINNING);
  Node *current = root;
  Node *open_curly = init_node(NULL, "", SEPARATOR);
  curly_stack *stack = malloc(sizeof(curly_stack));
  stack->top = -1; 
  Token *for_update_tokens[MAX_CURLY_STACK_LENGTH];
  int for_update_top = -1;
  Token *pending_for_update = NULL;

  while(current_token->type != END_OF_TOKENS){
    if(current == NULL) break;
    switch(current_token->type){
      case KEYWORD:
        if(strcmp(current_token->value, "EXIT") == 0) current = handle_exit_syscall(root, current_token, current);
        else if(strcmp(current_token->value, "INT") == 0) current = create_variables(current_token, current);
        else if(strcmp(current_token->value, "IF") == 0) current = create_if_statement(current_token, current);
        else if(strcmp(current_token->value, "ELSE") == 0){
          Node *else_node = init_node(NULL, "ELSE", KEYWORD);
          current->right = else_node;
          current = else_node;
        } 
        else if(strcmp(current_token->value, "WHILE") == 0) current = create_if_statement(current_token, current);
        else if(strcmp(current_token->value, "WRITE") == 0) current = handle_write_node(current_token, current);
        else if(strcmp(current_token->value, "READ") == 0) current = handle_read_node(current_token, current);
        else if(strcmp(current_token->value, "BREAK") == 0 || strcmp(current_token->value, "CONTINUE") == 0){
          Node *jump_node = init_node(NULL, current_token->value, KEYWORD);
          current->left = jump_node;
          current = jump_node;
          current_token++;
          if(strcmp(current_token->value, ";") != 0) print_error("Expected ;", current_token->line_num);
          Node *semi_node = init_node(NULL, current_token->value, SEPARATOR);
          jump_node->right = semi_node; 
          current = semi_node;
        }
        else if(strcmp(current_token->value, "SWITCH") == 0) current = create_switch_statement(current_token, current);
        else if(strcmp(current_token->value, "CASE") == 0) current = create_case_statement(current_token, current);
        else if(strcmp(current_token->value, "DEFAULT") == 0) current = create_default_statement(current_token, current);
        
        else if(strcmp(current_token->value, "FUNC") == 0) current = create_function_declaration(current_token, current);
        else if(strcmp(current_token->value, "RETURN") == 0) current = create_return_statement(current_token, current);

        else if(strcmp(current_token->value, "FOR") == 0){
          current_token++; 
          if(strcmp(current_token->value, "(") == 0) current_token++;
          current = create_variable_reusage(current_token, current);
          while(strcmp(current_token->value, ";") != 0) current_token++;
          current_token++; 
          Node *while_node = init_node(NULL, "WHILE", KEYWORD);
          current->left = while_node;
          current = while_node;
          Node *open_paren_node = init_node(NULL, "(", SEPARATOR);
          current->left = open_paren_node;
          Token *cond_start = current_token;
          while(current_token->type != COMP && strcmp(current_token->value, ";") != 0) current_token++;
          if(current_token->type == COMP) {
            Node *comp_node = init_node(NULL, current_token->value, current_token->type);
            open_paren_node->left = comp_node;
            Node *left_expr = init_node(NULL, cond_start->value, cond_start->type);
            comp_node->left = left_expr;
            current_token++; 
            Node *right_expr = init_node(NULL, current_token->value, current_token->type);
            comp_node->right = right_expr;
            while(strcmp(current_token->value, ";") != 0) current_token++;
          }
          Node *close_paren_node = init_node(NULL, ")", SEPARATOR);
          open_paren_node->right = close_paren_node;
          current = close_paren_node;
          current_token++; 
          pending_for_update = current_token;
          while(strcmp(current_token->value, ")") != 0) current_token++;
        }
        break;
      case SEPARATOR:
        if(strcmp(current_token->value, "{") == 0){
          Token *temp = current_token;
          open_curly = init_node(NULL, temp->value, SEPARATOR);
          current->left = open_curly;
          current = open_curly;
          push_curly(stack, open_curly);
          current = peek_curly(stack);
          for_update_top++;
          for_update_tokens[for_update_top] = pending_for_update;
          pending_for_update = NULL; 
        }
        if(strcmp(current_token->value, "}") == 0){
          Node *close_curly = NULL;
          open_curly = pop_curly(stack);
          if(open_curly == NULL){ printf("ERROR: Expected Open Parenthesis!\n"); exit(1); }
          if(for_update_top >= 0) {
            Token *incr_token = for_update_tokens[for_update_top];
            for_update_top--;
            if(incr_token != NULL) current = create_variable_reusage(incr_token, current);
          }
          close_curly = init_node(NULL, current_token->value, current_token->type);
          current->right = close_curly;
          current = close_curly;
        }
        break; 
      case OPERATOR: case INT: case STRING: case COMP: case BEGINNING: case END_OF_TOKENS:
        break;
      case IDENTIFIER:
        // --- THE FIX: Ignore the identifier if it is the name of a function declaration! ---
        if (current_token > &tokens[0] && (current_token-1)->type == KEYWORD && strcmp((current_token-1)->value, "FUNC") == 0) {
            break; 
        }
        
        if((current_token+1)->type == SEPARATOR && strcmp((current_token+1)->value, "(") == 0) {
             current = create_variable_reusage(current_token, current);
        } else {
            current_token--;
            if(current_token->type == SEPARATOR && ((strcmp(current_token->value, ";") == 0) || (strcmp(current_token->value, "}") == 0) || (strcmp(current_token->value, "{") == 0))){
              current_token++;
              current = create_variable_reusage(current_token, current);
            } else current_token++;
        }
        break;
    }
    current_token++;
  }
  free(stack);
  return root;
}