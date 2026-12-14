#include "codegen.h"

#include <stdio.h>

static const char *type_word(TypeKind k) {
    switch (k) {
    case TY_INT: return "adad";
    case TY_FLOAT: return "ashariya";
    case TY_CHAR: return "harf";
    case TY_BOOL: return "mantiqi";
    case TY_VOID: return "khali";
    default: return "?";
    }
}

static void print_operand(FILE *f, TacOperand o) {
    switch (o.kind) {
    case TOP_TEMP: fprintf(f, "t%d", o.u.temp_id); break;
    case TOP_VAR: fprintf(f, "%s", o.u.name ? o.u.name : "?"); break;
    case TOP_INT_CONST: fprintf(f, "%d", o.u.int_val); break;
    case TOP_FLOAT_CONST: fprintf(f, "%g", o.u.float_val); break;
    case TOP_LABEL: fprintf(f, "L%d", o.u.label_id); break;
    case TOP_STRING_LABEL: fprintf(f, "str%d", o.u.string_id); break;
    case TOP_NAME: fprintf(f, "%s", o.u.name ? o.u.name : "?"); break;
    default: fprintf(f, "_"); break;
    }
}

static void print_escaped(FILE *f, const char *s) {
    fputc('"', f);
    if (s) {
        for (; *s; s++) {
            if (*s == '\n') fputs("\\n", f);
            else if (*s == '\t') fputs("\\t", f);
            else if (*s == '"') fputs("\\\"", f);
            else if (*s == '\\') fputs("\\\\", f);
            else if (*s == '\0') fputs("\\0", f);
            else fputc(*s, f);
        }
    }
    fputc('"', f);
}

static void print_instr(FILE *f, const TacInstr *in) {
    switch (in->op) {
    case TAC_LABEL:
        print_operand(f, in->result);
        fputs(":\n", f);
        return;

    case TAC_ASSIGN:
        fputs("  ", f);
        print_operand(f, in->result);
        fputs(" = ", f);
        print_operand(f, in->arg1);
        fputs("\n", f);
        return;

    case TAC_ADD: case TAC_SUB: case TAC_MUL: case TAC_DIV: case TAC_MOD:
    case TAC_FADD: case TAC_FSUB: case TAC_FMUL: case TAC_FDIV:
    case TAC_EQ: case TAC_NE: case TAC_LT: case TAC_LE: case TAC_GT: case TAC_GE:
    case TAC_FEQ: case TAC_FNE: case TAC_FLT: case TAC_FLE: case TAC_FGT: case TAC_FGE: {
        const char *sym = "?";
        if (in->op == TAC_ADD || in->op == TAC_FADD) sym = "+";
        else if (in->op == TAC_SUB || in->op == TAC_FSUB) sym = "-";
        else if (in->op == TAC_MUL || in->op == TAC_FMUL) sym = "*";
        else if (in->op == TAC_DIV || in->op == TAC_FDIV) sym = "/";
        else if (in->op == TAC_MOD) sym = "%";
        else if (in->op == TAC_EQ || in->op == TAC_FEQ) sym = "==";
        else if (in->op == TAC_NE || in->op == TAC_FNE) sym = "!=";
        else if (in->op == TAC_LT || in->op == TAC_FLT) sym = "<";
        else if (in->op == TAC_LE || in->op == TAC_FLE) sym = "<=";
        else if (in->op == TAC_GT || in->op == TAC_FGT) sym = ">";
        else if (in->op == TAC_GE || in->op == TAC_FGE) sym = ">=";
        fputs("  ", f);
        print_operand(f, in->result);
        fputs(" = ", f);
        print_operand(f, in->arg1);
        fprintf(f, " %s ", sym);
        print_operand(f, in->arg2);
        fputs("\n", f);
        return;
    }

    case TAC_NEG: case TAC_FNEG:
        fputs("  ", f);
        print_operand(f, in->result);
        fputs(" = -", f);
        print_operand(f, in->arg1);
        fputs("\n", f);
        return;

    case TAC_NOT:
        fputs("  ", f);
        print_operand(f, in->result);
        fputs(" = not ", f);
        print_operand(f, in->arg1);
        fputs("\n", f);
        return;

    case TAC_ITOF:
        fputs("  ", f);
        print_operand(f, in->result);
        fputs(" = itof ", f);
        print_operand(f, in->arg1);
        fputs("\n", f);
        return;

    case TAC_GOTO:
        fputs("  goto ", f);
        print_operand(f, in->result);
        fputs("\n", f);
        return;

    case TAC_IF_FALSE:
        fputs("  ifFalse ", f);
        print_operand(f, in->arg1);
        fputs(" goto ", f);
        print_operand(f, in->result);
        fputs("\n", f);
        return;

    case TAC_IF_TRUE:
        fputs("  if ", f);
        print_operand(f, in->arg1);
        fputs(" goto ", f);
        print_operand(f, in->result);
        fputs("\n", f);
        return;

    case TAC_PARAM:
        fputs("  param ", f);
        print_operand(f, in->arg1);
        fputs("\n", f);
        return;

    case TAC_CALL:
        fputs("  ", f);
        if (in->result.kind != TOP_NONE) {
            print_operand(f, in->result);
            fputs(" = ", f);
        }
        fputs("call ", f);
        print_operand(f, in->arg1);
        fputs(", ", f);
        print_operand(f, in->arg2);
        fputs("\n", f);
        return;

    case TAC_RET:
        fputs("  ret", f);
        if (in->arg1.kind != TOP_NONE) {
            fputc(' ', f);
            print_operand(f, in->arg1);
        }
        fputs("\n", f);
        return;

    case TAC_ALOAD:
        fputs("  ", f);
        print_operand(f, in->result);
        fputs(" = ", f);
        print_operand(f, in->arg1);
        fputc('[', f);
        print_operand(f, in->arg2);
        fputs("]\n", f);
        return;

    case TAC_ASTORE:
        fputs("  ", f);
        print_operand(f, in->arg1);
        fputc('[', f);
        print_operand(f, in->arg2);
        fputs("] = ", f);
        print_operand(f, in->result);
        fputs("\n", f);
        return;

    case TAC_PRINT_INT:
        fputs("  print_int ", f); print_operand(f, in->arg1); fputs("\n", f); return;
    case TAC_PRINT_FLOAT:
        fputs("  print_float ", f); print_operand(f, in->arg1); fputs("\n", f); return;
    case TAC_PRINT_CHAR:
        fputs("  print_char ", f); print_operand(f, in->arg1); fputs("\n", f); return;
    case TAC_PRINT_STR:
        fputs("  print_str ", f); print_operand(f, in->arg1); fputs("\n", f); return;

    case TAC_READ_INT:
        fputs("  read_int ", f); print_operand(f, in->result); fputs("\n", f); return;
    case TAC_READ_FLOAT:
        fputs("  read_float ", f); print_operand(f, in->result); fputs("\n", f); return;
    case TAC_READ_CHAR:
        fputs("  read_char ", f); print_operand(f, in->result); fputs("\n", f); return;

    default:
        fputs("  ???\n", f);
        return;
    }
}

static void tac_write_body(const TacProgram *prog, FILE *f, const char *banner) {
    int i, j;

    fprintf(f, "%s", banner);

    for (i = 0; i < prog->string_count; i++) {
        fprintf(f, "str%d = ", prog->strings[i].id);
        print_escaped(f, prog->strings[i].text);
        fputs("\n", f);
    }

    for (i = 0; i < prog->global_count; i++) {
        const TacGlobal *g = &prog->globals[i];
        fprintf(f, "global %s : ", g->name);
        if (g->array_len > 0)
            fprintf(f, "%s[%d]", type_word(g->type_kind), g->array_len);
        else
            fprintf(f, "%s", type_word(g->type_kind));
        if (g->has_init) {
            if (g->type_kind == TY_FLOAT)
                fprintf(f, " = %g", g->float_init);
            else
                fprintf(f, " = %d", g->int_init);
        }
        fputs("\n", f);
    }

    if (prog->string_count > 0 || prog->global_count > 0)
        fputs("\n", f);

    for (i = 0; i < prog->func_count; i++) {
        const TacFunction *fn = &prog->funcs[i];
        fprintf(f, "func %s, %d\n", fn->name, fn->nparams);
        for (j = 0; j < fn->local_count; j++) {
            const TacLocal *lc = &fn->locals[j];
            fprintf(f, "local %s : ", lc->name);
            if (lc->array_len > 0)
                fprintf(f, "%s[%d]\n", type_word(lc->type_kind), lc->array_len);
            else
                fprintf(f, "%s\n", type_word(lc->type_kind));
        }
        for (j = 0; j < fn->instr_count; j++)
            print_instr(f, &fn->instrs[j]);
        fputs("endfunc\n\n", f);
    }
}

void tac_write_text(const TacProgram *prog, FILE *f) {
    tac_write_body(prog, f, "# CITU TAC v1\n");
}

void tac_write_opt1_text(const TacProgram *prog, FILE *f) {
    tac_write_body(prog, f, "# CITU TAC v1 (opt1)\n");
}

void tac_write_opt2_text(const TacProgram *prog, FILE *f) {
    tac_write_body(prog, f, "# CITU TAC v1 (opt2)\n");
}
