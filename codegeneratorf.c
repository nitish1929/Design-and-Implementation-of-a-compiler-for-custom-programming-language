#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <search.h>
#include <ctype.h>
#include <assert.h>

#include "lexerf.h"
#include "parserf.h"
#include "./hashmap/hashmapoperators.h"
#include "./hashmap/hashmap.h"

#define MAX_STACK_SIZE_SIZE 1024

char *curly_stack[MAX_STACK_SIZE_SIZE];
size_t curly_stack_size = 0;
int curly_count = 0;
int global_curly = 0;

int label_number = 0;
int loop_label_number = 0;
int text_label = 0;

const unsigned initial_size = 100;
struct hashmap_s hashmap;

int pending_if_end = 0;
int pending_if_end_id = -1;

// --- STATE TRACKERS ---
size_t current_rbp_offset = 0;
size_t scope_stack[MAX_STACK_SIZE_SIZE];
int scope_stack_top = -1;

int loop_start_stack[MAX_STACK_SIZE_SIZE];
int loop_exit_stack[MAX_STACK_SIZE_SIZE];
size_t loop_rbp_base[MAX_STACK_SIZE_SIZE];
size_t switch_cond_stack[MAX_STACK_SIZE_SIZE];
size_t switch_flag_stack[MAX_STACK_SIZE_SIZE];
int loop_stack_top = -1;

int pending_case_skip = -1; 

// --- FUNCTION SCOPE TRACKERS ---
size_t saved_rbp_offset_stack[MAX_STACK_SIZE_SIZE];
int saved_rbp_top = -1;
size_t current_scope_domain = 0;
// -------------------------------

size_t local_off(size_t val) { return val % 1000000; }

typedef enum{
  ADD, SUB, DIV, MUL, MOD,
  BIT_AND, BIT_OR, BIT_XOR,
  NOT_OPERATOR
} OperatorType;

void create_label(FILE *file, int num){ label_number--; fprintf(file, "label%d:\n", num); }
void create_end_loop(FILE *file){ loop_label_number--; fprintf(file, "  jmp loop%d\n", loop_label_number); }
void create_loop_label(FILE *file){ fprintf(file, "loop%d:\n", loop_label_number); loop_label_number++; }

void curly_stack_push(char *value){ curly_stack_size++; curly_stack[curly_stack_size] = value; }
char *curly_stack_pop(){ if(curly_stack_size == 0) return NULL; char *result = curly_stack[curly_stack_size]; curly_stack_size--; return result; }

static int log_and_free_out_of_scope(void* const context, struct hashmap_element_s* const e){
  size_t scope_base = *(size_t*)context;
  if(*(size_t*)e->data > scope_base){
    if(hashmap_remove(&hashmap, e->key, strlen(e->key)) != 0) printf("COULD NOT REMOVE ELEMENT\n");
  }
  return 0;
}

void push(char *reg, FILE *file){ fprintf(file, "  push %s\n", reg); }
void pop(char *reg, FILE *file){ fprintf(file, "  pop %s\n", reg); }
void mov(char *reg1, char *reg2, FILE *file){ fprintf(file, "  mov %s, %s\n", reg1, reg2); }

OperatorType check_operator(Node *node){
  if(node->type != OPERATOR) return NOT_OPERATOR;
  if(strcmp(node->value, "+") == 0) return ADD;
  if(strcmp(node->value, "-") == 0) return SUB;
  if(strcmp(node->value, "/") == 0) return DIV;
  if(strcmp(node->value, "*") == 0) return MUL;
  if(strcmp(node->value, "%") == 0) return MOD;
  if(strcmp(node->value, "&") == 0) return BIT_AND;
  if(strcmp(node->value, "|") == 0) return BIT_OR;
  if(strcmp(node->value, "^") == 0) return BIT_XOR;
  return NOT_OPERATOR;
}

void generate_operator_code(Node *node, FILE *file);

int mov_if_var_or_not(char *reg, Node *node, FILE *file){
  if(node->type == IDENTIFIER){
    size_t *value = hashmap_get(&hashmap, node->value, strlen(node->value));
    if(value == NULL){ printf("ERROR: Variable %s not declared in current scope\n", node->value); exit(1); }
    
    if (node->right != NULL && node->right->type != SEPARATOR) { 
        push("rax", file); push("rbx", file); push("rdx", file);
        Node *idx = node->right;
        if (idx->type == INT) { fprintf(file, "  mov rcx, %s\n", idx->value); } 
        else if (idx->type == IDENTIFIER && (idx->right == NULL || idx->right->type == SEPARATOR)) {
            size_t *idx_loc = hashmap_get(&hashmap, idx->value, strlen(idx->value));
            fprintf(file, "  mov rcx, QWORD [rbp - %zu]\n", local_off(*idx_loc));
        } else { generate_operator_code(idx, file); pop("rcx", file); }
        
        fprintf(file, "  mov r8, rbp\n  sub r8, %zu\n  mov r9, rcx\n  imul r9, 8\n  sub r8, r9\n  mov r8, QWORD [r8]\n", local_off(*value));
        pop("rdx", file); pop("rbx", file); pop("rax", file);
        fprintf(file, "  mov %s, r8\n", reg);
    } else { 
        fprintf(file, "  mov %s, QWORD [rbp - %zu]\n", reg, local_off(*value));
    }
    return 0;
  }
  if(node->type == INT){ fprintf(file, "  mov %s, %s\n", reg, node->value); return 0; }
  return -1;
}

void evaluate_function_call(Node *node, FILE *file) {
    char *abi_regs[] = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};
    int arg_count = 0;
    Node *arg_wrapper = node->right;
    
    while(arg_wrapper) {
        Node *arg = arg_wrapper->left;
        if (arg->type == INT) {
            fprintf(file, "  mov rax, %s\n", arg->value);
            push("rax", file);
        } else if (arg->type == IDENTIFIER && (arg->right == NULL || arg->right->type == SEPARATOR)) {
            mov_if_var_or_not("rax", arg, file);
            push("rax", file);
        } else {
            generate_operator_code(arg, file); 
        }
        arg_count++;
        arg_wrapper = arg_wrapper->right;
    }
    
    for (int i = arg_count - 1; i >= 0; i--) {
        pop(abi_regs[i], file);
    }
    
    fprintf(file, "  push r15\n");       
    fprintf(file, "  mov r15, rsp\n");   
    fprintf(file, "  and rsp, -16\n");   
    fprintf(file, "  xor rax, rax\n");   
    fprintf(file, "  call user_func_%s\n", node->left->value);
    fprintf(file, "  mov rsp, r15\n");   
    fprintf(file, "  pop r15\n");        
}

void generate_operator_code(Node *node, FILE *file) {
    if (node == NULL) return;
    
    if (node->type == KEYWORD && strcmp(node->value, "CALL") == 0) {
        evaluate_function_call(node, file);
        push("rax", file); 
        return;
    }
    
    if (node->type == INT || node->type == IDENTIFIER) { mov_if_var_or_not("rax", node, file); push("rax", file); return; }
    if (node->type == OPERATOR) {
        generate_operator_code(node->left, file);
        generate_operator_code(node->right, file);
        pop("rbx", file); pop("rax", file); 
        OperatorType oper_type = check_operator(node);
        switch (oper_type) {
            case ADD: fprintf(file, "  add rax, rbx\n"); break;
            case SUB: fprintf(file, "  sub rax, rbx\n"); break;
            case MUL: fprintf(file, "  mul rbx\n"); break;
            case DIV: fprintf(file, "  xor rdx, rdx\n  div rbx\n"); break;
            case MOD: fprintf(file, "  xor rdx, rdx\n  div rbx\n"); break;
            case BIT_AND: fprintf(file, "  and rax, rbx\n"); break;
            case BIT_OR: fprintf(file, "  or rax, rbx\n"); break;
            case BIT_XOR: fprintf(file, "  xor rax, rbx\n"); break;
            default: printf("ERROR: Invalid Syntax Operator\n"); exit(1);
        }
        if (oper_type != MOD) push("rax", file); else push("rdx", file);
    }
}

void evaluate_boolean_expression(Node *node, FILE *file) {
    if (node == NULL) return;
    if (node->type == COMP) {
        if (node->left->type == INT || node->left->type == IDENTIFIER) mov_if_var_or_not("rax", node->left, file);
        else { generate_operator_code(node->left, file); pop("rax", file); }
        push("rax", file);
        if (node->right->type == INT || node->right->type == IDENTIFIER) mov_if_var_or_not("rbx", node->right, file);
        else { generate_operator_code(node->right, file); pop("rbx", file); }
        pop("rax", file);
        fprintf(file, "  cmp rax, rbx\n");
        if(strcmp(node->value, "EQ") == 0 || strcmp(node->value, "==") == 0){ fprintf(file, "  sete al\n"); } 
        else if(strcmp(node->value, "NEQ") == 0 || strcmp(node->value, "!=") == 0){ fprintf(file, "  setne al\n"); } 
        else if(strcmp(node->value, "LESS") == 0 || strcmp(node->value, "<") == 0){ fprintf(file, "  setl al\n"); } 
        else if(strcmp(node->value, "GREATER") == 0 || strcmp(node->value, ">") == 0){ fprintf(file, "  setg al\n"); } 
        else if(strcmp(node->value, "<=") == 0){ fprintf(file, "  setle al\n"); } 
        else if(strcmp(node->value, ">=") == 0){ fprintf(file, "  setge al\n"); }
        fprintf(file, "  movzx rax, al\n"); 
        return;
    }
    if (strcmp(node->value, "&&") == 0) {
        evaluate_boolean_expression(node->left, file); push("rax", file);
        evaluate_boolean_expression(node->right, file); pop("rbx", file);
        fprintf(file, "  and rax, rbx\n"); return;
    }
    if (strcmp(node->value, "||") == 0) {
        evaluate_boolean_expression(node->left, file); push("rax", file);
        evaluate_boolean_expression(node->right, file); pop("rbx", file);
        fprintf(file, "  or rax, rbx\n"); return;
    }
}

void traverse_tree(Node *node, int is_left, FILE *file, int syscall_number){
  (void)is_left; 
  if(node == NULL) return;

  if (pending_if_end) {
    if (strcmp(node->value, "ELSE") == 0) {} 
    else if (node->type == IDENTIFIER || strcmp(node->value, "EXIT") == 0 || strcmp(node->value, "WRITE") == 0 || strcmp(node->value, "IF") == 0 || strcmp(node->value, "WHILE") == 0 || strcmp(node->value, "INT") == 0 || strcmp(node->value, "READ") == 0 || strcmp(node->value, "FOR") == 0 || strcmp(node->value, "BREAK") == 0 || strcmp(node->value, "CONTINUE") == 0 || strcmp(node->value, "SWITCH") == 0 || strcmp(node->value, "CASE") == 0 || strcmp(node->value, "DEFAULT") == 0 || strcmp(node->value, "FUNC") == 0 || strcmp(node->value, "RETURN") == 0 || strcmp(node->value, "CALL") == 0) {
      fprintf(file, "label_end%d:\n", pending_if_end_id); pending_if_end = 0; 
    }
  }

  if(strcmp(node->value, "EXIT") == 0) syscall_number = 60;
  
  else if (strcmp(node->value, "FUNC") == 0) {
      Node *name_node = node->left;
      
      label_number++;
      int func_skip_label = label_number;
      
      fprintf(file, "  jmp func_skip_%d\n", func_skip_label);
      fprintf(file, "user_func_%s:\n", name_node->value);
      fprintf(file, "  push rbp\n  mov rbp, rsp\n");
      
      saved_rbp_top++;
      saved_rbp_offset_stack[saved_rbp_top] = current_rbp_offset;
      current_scope_domain += 1000000;
      current_rbp_offset = current_scope_domain;
      
      char *abi_regs[] = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};
      int param_idx = 0;
      Node *param = name_node->right;
      while (param) {
          current_rbp_offset += 8;
          size_t *cur_size = malloc(sizeof(size_t));
          *cur_size = current_rbp_offset;
          hashmap_put(&hashmap, param->value, strlen(param->value), cur_size);
          
          fprintf(file, "  sub rsp, 8\n");
          fprintf(file, "  mov QWORD [rbp - %zu], %s\n", local_off(current_rbp_offset), abi_regs[param_idx]);
          
          param = param->right;
          param_idx++;
      }
      
      char *f_str = malloc(32);
      sprintf(f_str, "F_%d", func_skip_label);
      curly_stack_push(f_str);
      
      node->left = name_node->left; 
  }
  else if (strcmp(node->value, "RETURN") == 0) {
      if (node->left) {
          Node *expr = node->left;
          if (expr->type == INT) { fprintf(file, "  mov rax, %s\n", expr->value); } 
          else if (expr->type == IDENTIFIER && (expr->right == NULL || expr->right->type == SEPARATOR)) { mov_if_var_or_not("rax", expr, file); } 
          else { generate_operator_code(expr, file); pop("rax", file); }
      } else {
          fprintf(file, "  xor rax, rax\n");
      }
      fprintf(file, "  mov rsp, rbp\n  pop rbp\n  ret\n");
  }
  else if (strcmp(node->value, "CALL") == 0) {
      evaluate_function_call(node, file);
  }
  
  else if(strcmp(node->value, "INT") == 0){
    Node *identifier = node->left;
    if(hashmap_get(&hashmap, identifier->value, strlen(identifier->value)) != NULL){ printf("ERROR: Variable %s is already declared\n", identifier->value); exit(1); }
    if (identifier->right != NULL && identifier->right->type != SEPARATOR) {
        int arr_size = atoi(identifier->right->value);
        current_rbp_offset += 8; 
        size_t *cur_size = malloc(sizeof(size_t));
        *cur_size = current_rbp_offset;
        hashmap_put(&hashmap, identifier->value, strlen(identifier->value), cur_size);
        current_rbp_offset += (arr_size - 1) * 8; 
        fprintf(file, "  sub rsp, %d\n", arr_size * 8);
        for(int i = 0; i < arr_size; i++) fprintf(file, "  mov QWORD [rbp - %zu], 0\n", local_off(*cur_size) + (i*8));
    } 
    else {
        current_rbp_offset += 8;
        size_t *cur_size = malloc(sizeof(size_t));
        *cur_size = current_rbp_offset;
        hashmap_put(&hashmap, identifier->value, strlen(identifier->value), cur_size);
        fprintf(file, "  sub rsp, 8\n");

        Node *equals = identifier->left;
        if (equals != NULL && strcmp(equals->value, "=") == 0) {
            Node *rhs = equals->left;
            if (rhs->type == INT) { fprintf(file, "  mov QWORD [rbp - %zu], %s\n", local_off(current_rbp_offset), rhs->value); } 
            else if (rhs->type == IDENTIFIER && (rhs->right == NULL || rhs->right->type == SEPARATOR)) {
                size_t *rhs_val = hashmap_get(&hashmap, rhs->value, strlen(rhs->value));
                fprintf(file, "  mov rax, QWORD [rbp - %zu]\n  mov QWORD [rbp - %zu], rax\n", local_off(*rhs_val), local_off(current_rbp_offset));
            } else { generate_operator_code(rhs, file); pop("rax", file); fprintf(file, "  mov QWORD [rbp - %zu], rax\n", local_off(current_rbp_offset)); }
        } else fprintf(file, "  mov QWORD [rbp - %zu], 0\n", local_off(current_rbp_offset)); 
    }
    node->left = NULL;
  } 
  else if(strcmp(node->value, "IF") == 0){
    curly_stack_push("IF");
    evaluate_boolean_expression(node->left->left, file);
    fprintf(file, "  cmp rax, 1\n  jne label%d\n", curly_count);
    label_number++; node->left->left = NULL;
  } 
  else if(strcmp(node->value, "ELSE") == 0) {
    char *e_str = malloc(20); sprintf(e_str, "E_%d", pending_if_end_id); curly_stack_push(e_str); pending_if_end = 0; 
  } 
  else if(strcmp(node->value, "WHILE") == 0){
    curly_stack_push("W"); create_loop_label(file);
    loop_stack_top++;
    loop_start_stack[loop_stack_top] = loop_label_number - 1;
    loop_exit_stack[loop_stack_top] = curly_count;
    loop_rbp_base[loop_stack_top] = current_rbp_offset;
    evaluate_boolean_expression(node->left->left, file);
    fprintf(file, "  cmp rax, 1\n  jne label%d\n", curly_count);
    label_number++; node->left->left = NULL;
  } 
  else if(strcmp(node->value, "BREAK") == 0){
    if (loop_stack_top < 0) { printf("ERROR: break outside of loop\n"); exit(1); }
    size_t diff = current_rbp_offset - loop_rbp_base[loop_stack_top];
    if (diff > 0) fprintf(file, "  add rsp, %zu\n", diff); 
    fprintf(file, "  jmp label%d\n", loop_exit_stack[loop_stack_top]);
  }
  else if(strcmp(node->value, "CONTINUE") == 0){
    if (loop_stack_top < 0) { printf("ERROR: continue outside of loop\n"); exit(1); }
    size_t diff = current_rbp_offset - loop_rbp_base[loop_stack_top];
    if (diff > 0) fprintf(file, "  add rsp, %zu\n", diff); 
    if (loop_start_stack[loop_stack_top] != -1) fprintf(file, "  jmp loop%d\n", loop_start_stack[loop_stack_top]);
  }
  else if (strcmp(node->value, "SWITCH") == 0) {
    if (node->left->left->type == INT || node->left->left->type == IDENTIFIER) mov_if_var_or_not("rax", node->left->left, file);
    else { generate_operator_code(node->left->left, file); pop("rax", file); }
    
    current_rbp_offset += 8;
    size_t cond_off = current_rbp_offset;
    fprintf(file, "  sub rsp, 8\n  mov QWORD [rbp - %zu], rax\n", local_off(cond_off));
    
    current_rbp_offset += 8;
    size_t flag_off = current_rbp_offset;
    fprintf(file, "  sub rsp, 8\n  mov QWORD [rbp - %zu], 0\n", local_off(flag_off));
    
    loop_stack_top++;
    loop_start_stack[loop_stack_top] = -1;
    loop_exit_stack[loop_stack_top] = curly_count; 
    loop_rbp_base[loop_stack_top] = current_rbp_offset - 16;
    
    switch_cond_stack[loop_stack_top] = cond_off;
    switch_flag_stack[loop_stack_top] = flag_off;
    
    curly_stack_push("S");
    label_number++; 
    node->left->left = NULL; 
  }
  else if (strcmp(node->value, "CASE") == 0) {
    if (pending_case_skip != -1) { fprintf(file, "case_skip_%d:\n", pending_case_skip); }
    
    if (node->left->type == INT || node->left->type == IDENTIFIER) mov_if_var_or_not("rax", node->left, file);
    else { generate_operator_code(node->left, file); pop("rax", file); }
    
    size_t cond_off = switch_cond_stack[loop_stack_top];
    size_t flag_off = switch_flag_stack[loop_stack_top];

    fprintf(file, "  mov rbx, QWORD [rbp - %zu]\n  cmp rax, rbx\n  je case_match_%d\n", local_off(cond_off), label_number);
    fprintf(file, "  cmp QWORD [rbp - %zu], 1\n  je case_match_%d\n", local_off(flag_off), label_number);
    fprintf(file, "  jmp case_skip_%d\ncase_match_%d:\n", label_number, label_number);
    fprintf(file, "  mov QWORD [rbp - %zu], 1\n", local_off(flag_off));
    
    pending_case_skip = label_number;
    label_number++;
    node->left = NULL; 
  }
  else if (strcmp(node->value, "DEFAULT") == 0) {
    if (pending_case_skip != -1) { fprintf(file, "case_skip_%d:\n", pending_case_skip); pending_case_skip = -1; }
    size_t flag_off = switch_flag_stack[loop_stack_top];
    fprintf(file, "  mov QWORD [rbp - %zu], 1\n", local_off(flag_off));
    node->left = NULL;
  }
  else if(strcmp(node->value, "WRITE") == 0){
    Node *string_node = node->left;
    Node *number_node = string_node->left; 
    
    if(string_node->type == IDENTIFIER && string_node->right == NULL){
      mov_if_var_or_not("rsi", string_node, file);
      mov("rdi", "printf_format", file);
      
      fprintf(file, "  push r15\n");
      fprintf(file, "  mov r15, rsp\n");
      fprintf(file, "  and rsp, -16\n");
      fprintf(file, "  xor rax, rax\n");
      fprintf(file, "  call printf WRT ..plt\n");
      fprintf(file, "  mov rsp, r15\n");
      fprintf(file, "  pop r15\n");
    } else {
      char *text = malloc(sizeof(char) * 8); sprintf(text, "text%d", text_label);
      fprintf(file, "section .data\n  %s db \"%s\", 10\nsection .text\n", text, string_node->value);
      
      if (number_node->type == INT) { fprintf(file, "  mov rdx, %s\n", number_node->value); }
      else if (number_node->type == IDENTIFIER && (number_node->right == NULL || number_node->right->type == SEPARATOR)) { mov_if_var_or_not("rdx", number_node, file); }
      else { generate_operator_code(number_node, file); pop("rdx", file); }
      
      mov("rax", "1", file); mov("rdi", "1", file); mov("rsi", text, file);
      text_label++; free(text); fprintf(file, "  syscall\n");
    }
  } 
  else if(strcmp(node->value, "READ") == 0){
    fprintf(file, "  sub rsp, 8\n  mov QWORD [rsp], 0\n"); 
    fprintf(file, "  mov rax, 0\n  mov rdi, 0\n  mov rsi, rsp\n  mov rdx, 8\n  syscall\n");
    fprintf(file, "  xor rax, rax\n  xor rbx, rbx\n  mov rcx, rsp\n  mov r10, 10\natoi_loop_%d:\n", label_number);
    fprintf(file, "  mov bl, byte [rcx]\n  cmp bl, 10\n  je atoi_done_%d\n  cmp bl, 0\n  je atoi_done_%d\n", label_number, label_number);
    fprintf(file, "  sub bl, '0'\n  mul r10\n  add rax, rbx\n  inc rcx\n  jmp atoi_loop_%d\natoi_done_%d:\n", label_number, label_number);
    label_number++; 
    fprintf(file, "  add rsp, 8\n"); 

    Node *target_var = node->left;
    if (target_var && target_var->type == IDENTIFIER) {
        size_t *var_location = hashmap_get(&hashmap, target_var->value, strlen(target_var->value));
        if (target_var->right != NULL && target_var->right->type != SEPARATOR) {
            push("rax", file); 
            Node *idx = target_var->right;
            if (idx->type == INT) { fprintf(file, "  mov rcx, %s\n", idx->value); } 
            else if (idx->type == IDENTIFIER && (idx->right == NULL || idx->right->type == SEPARATOR)) {
                size_t *idx_loc = hashmap_get(&hashmap, idx->value, strlen(idx->value));
                fprintf(file, "  mov rcx, QWORD [rbp - %zu]\n", local_off(*idx_loc));
            } else { generate_operator_code(idx, file); pop("rcx", file); }
            
            fprintf(file, "  mov r8, rbp\n  sub r8, %zu\n  mov r9, rcx\n  imul r9, 8\n  sub r8, r9\n", local_off(*var_location));
            pop("rax", file); 
            fprintf(file, "  mov QWORD [r8], rax\n");
        } else {
            fprintf(file, "  mov QWORD [rbp - %zu], rax\n", local_off(*var_location));
        }
    }
  }

  if(node->type == IDENTIFIER){
    if(syscall_number == 60){
       size_t *var_value = hashmap_get(&hashmap, node->value, strlen(node->value));
       fprintf(file, "  mov rdi, QWORD [rbp - %zu]\n", local_off(*var_value));
       fprintf(file, "  mov rax, %d\n  syscall\n", syscall_number); syscall_number = 0;
    } else {
      Node *equals = node->left;
      if (equals != NULL && strcmp(equals->value, "=") == 0) {
          size_t *var_location = hashmap_get(&hashmap, node->value, strlen(node->value));
          if(var_location == NULL){ printf("ERROR: Variable %s is not declared in scope\n", node->value); exit(1); }
          Node *rhs = equals->left;

          if(rhs->type == INT) { fprintf(file, "  mov rax, %s\n", rhs->value); push("rax", file); } 
          else if(rhs->type == IDENTIFIER && (rhs->right == NULL || rhs->right->type == SEPARATOR)) { mov_if_var_or_not("rax", rhs, file); push("rax", file); } 
          else generate_operator_code(rhs, file); 

          if (equals->right != NULL) {
              Node *idx = equals->right;
              if (idx->type == INT) { fprintf(file, "  mov rcx, %s\n", idx->value); } 
              else if (idx->type == IDENTIFIER && (idx->right == NULL || idx->right->type == SEPARATOR)) {
                  size_t *idx_loc = hashmap_get(&hashmap, idx->value, strlen(idx->value));
                  fprintf(file, "  mov rcx, QWORD [rbp - %zu]\n", local_off(*idx_loc));
              } else { generate_operator_code(idx, file); pop("rcx", file); }
              
              fprintf(file, "  mov r8, rbp\n  sub r8, %zu\n  mov r9, rcx\n  imul r9, 8\n  sub r8, r9\n", local_off(*var_location));
              pop("rax", file); 
              fprintf(file, "  mov QWORD [r8], rax\n"); 
          } else {
              pop("rax", file);
              fprintf(file, "  mov QWORD [rbp - %zu], rax\n", local_off(*var_location));
          }
      }
      node->left = NULL;
    } 
  }

  if(strcmp(node->value, "{") == 0){
    scope_stack_top++;
    scope_stack[scope_stack_top] = current_rbp_offset;
    curly_count++;
    char *curly_count_string = malloc(sizeof(char) * 4);
    sprintf(curly_count_string, "%d", curly_count); curly_stack_push(curly_count_string);
  }

  if(strcmp(node->value, "}") == 0){
    char *current_curly = curly_stack_pop(); char *next_curly = curly_stack_pop();
    int is_switch = 0;
    int is_func = 0;
    
    if(next_curly && next_curly[0] == 'I'){
      int id = atoi(current_curly) - 1; fprintf(file, "  jmp label_end%d\n", id); create_label(file, id); 
      pending_if_end = 1; pending_if_end_id = id; global_curly = id;
    } else if(next_curly && next_curly[0] == 'E'){
      int id; sscanf(next_curly, "E_%d", &id); fprintf(file, "label_end%d:\n", id); global_curly = atoi(current_curly);
    } else if(next_curly && next_curly[0] == 'W'){
      create_end_loop(file); create_label(file, atoi(current_curly)-1); global_curly = atoi(current_curly);
      loop_stack_top--; 
    } 
    else if(next_curly && next_curly[0] == 'S'){
      is_switch = 1;
      int id = atoi(current_curly) - 1; 
      if (pending_case_skip != -1) { fprintf(file, "case_skip_%d:\n", pending_case_skip); pending_case_skip = -1; }
      create_label(file, id); global_curly = atoi(current_curly);
      loop_stack_top--;
    }
    else if(next_curly && next_curly[0] == 'F'){
      is_func = 1;
      int skip_id;
      sscanf(next_curly, "F_%d", &skip_id);
      
      fprintf(file, "  xor rax, rax\n"); 
      fprintf(file, "  mov rsp, rbp\n  pop rbp\n  ret\n");
      fprintf(file, "func_skip_%d:\n", skip_id);
      
      current_rbp_offset = saved_rbp_offset_stack[saved_rbp_top];
      saved_rbp_top--;
      global_curly = skip_id;
    }
    
    size_t prev_offset = scope_stack[scope_stack_top];
    scope_stack_top--;
    
    if (!is_func) {
        size_t diff = current_rbp_offset - prev_offset;
        if (diff > 0) fprintf(file, "  add rsp, %zu\n", diff);
        current_rbp_offset = prev_offset; 
    }

    if(is_switch){
      fprintf(file, "  add rsp, 16\n"); 
      current_rbp_offset -= 16;
    }

    size_t *scope_base = malloc(sizeof(size_t)); 
    *scope_base = is_func ? current_scope_domain : prev_offset;
    if(hashmap_iterate_pairs(&hashmap, log_and_free_out_of_scope, (void*)scope_base) != 0) exit(1);
    free(scope_base);
  }

  if(strcmp(node->value, ";") == 0){
    if(syscall_number == 60){
      fprintf(file, "  mov rax, %d\n  pop rdi\n  syscall\n", syscall_number); syscall_number = 0;
    }
  }
  
  traverse_tree(node->left, 1, file, syscall_number);
  traverse_tree(node->right, 0, file, syscall_number);
}

int generate_code(Node *root, char *filename){
  insert('-', "sub"); insert('+', "add"); insert('*', "mul"); insert('/', "div");
  FILE *file = fopen(filename, "w"); assert(file != NULL && "FILE COULD NOT BE OPENED\n"); printf("HERHE\n");
  assert(hashmap_create(initial_size, &hashmap) == 0 && "ERROR: Could not create hashmap\n");

  // --- THE FIX: C ESCAPE SEQUENCE FOR %ld IS %%ld ---
  fprintf(file, "section .data\n  printf_format: db '%%ld', 10, 0\nextern printf\nglobal main\nsection .text\nmain:\n");
  fprintf(file, "  push rbp\n  mov rbp, rsp\n"); 

  traverse_tree(root, 0, file, 0);
  if (pending_if_end) { fprintf(file, "label_end%d:\n", pending_if_end_id); pending_if_end = 0; }
  
  fprintf(file, "    ; Fallback safety exit\n");
  fprintf(file, "    mov rsp, rbp\n    pop rbp\n"); 
  fprintf(file, "    mov rax, 60\n    mov rdi, 0\n    syscall\n");
  fprintf(file, "section .note.GNU-stack noalloc noexec nowrite progbits\n");
  fclose(file); return 0;
}