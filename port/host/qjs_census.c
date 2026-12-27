// quickjs.c plus a heap census (test builds only): objects by function name or first property names, compared with the previous call
#include "quickjs.c"
typedef struct { char k[100]; int n, last; } CEnt; static CEnt *ce; static int nce;
static void cadd(const char *k) { unsigned h = 5381; for (const char *p = k; *p; p++) h = h * 33 + (uint8_t)*p; for (unsigned i = h & 32767;; i = (i + 1) & 32767) { if (!ce[i].k[0]) { if (++nce > 30000) return; snprintf(ce[i].k, sizeof ce[i].k, "%s", k); } if (!strcmp(ce[i].k, k)) { ce[i].n++; return; } } }
static int ccmp(const void *a, const void *b) { const CEnt *x = *(CEnt **)a, *y = *(CEnt **)b; return (y->n - y->last) - (x->n - x->last); }
void qjs_census(JSRuntime *rt) {
  JS_RunGC(rt); if (!ce) ce = calloc(32768, sizeof *ce); struct list_head *el; char k[256], b[64];
  list_for_each(el, &rt->gc_obj_list) { JSGCObjectHeader *g = list_entry(el, JSGCObjectHeader, link); int t = JS_GC_TYPE(g); if (t != JS_GC_OBJ_TYPE_JS_OBJECT) { snprintf(k, sizeof k, "<gc type %d>", t); cadd(k); continue; }
    JSObject *o = (JSObject *)g; if (o->class_id == JS_CLASS_BYTECODE_FUNCTION) { JSFunctionBytecode *f = o->u.func.function_bytecode; snprintf(k, sizeof k, "fn %s:%d", f->func_name ? JS_AtomGetStrRT(rt, b, sizeof b, f->func_name) : "?", f->line_num); cadd(k); continue; }
    int n = snprintf(k, sizeof k, "c%d {", o->class_id); JSShapeProperty *pr = get_shape_prop(o->shape); for (int i = 0; i < o->shape->prop_count && i < 5; i++) if (pr[i].atom) n += snprintf(k + n, sizeof k - n, "%.14s ", JS_AtomGetStrRT(rt, b, sizeof b, pr[i].atom)); cadd(k); }
  CEnt **v = malloc(nce * sizeof *v); int m = 0; for (int i = 0; i < 32768; i++) if (ce[i].k[0]) v[m++] = &ce[i]; qsort(v, m, sizeof *v, ccmp); printf("CENSUS\n"); for (int i = 0; i < m && i < 45; i++) printf("  %+d (%d) %s\n", v[i]->n - v[i]->last, v[i]->n, v[i]->k); for (int i = 0; i < 32768; i++) ce[i].last = ce[i].n, ce[i].n = 0; free(v);
}
