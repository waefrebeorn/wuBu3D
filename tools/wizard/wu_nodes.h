/* wu_nodes.h -- node graph: typed nodes, topo evaluation. C11. */
#ifndef WU_NODES_H
#define WU_NODES_H
#include <string.h>
typedef enum { WU_NODE_CONST, WU_NODE_ADD, WU_NODE_MUL, WU_NODE_SIN, WU_NODE_CLAMP } WuNodeOp;
typedef struct { WuNodeOp op; float value; int in[2]; } WuNode;
typedef struct { WuNode nodes[512]; int n; } WuGraph;
static inline int wu_graph_add(WuGraph*g,WuNodeOp op,float value,int a,int b){
 if(g->n>=512)return -1;
 g->nodes[g->n]=(WuNode){op,value,{a,b}}; return g->n++;
}
static inline float wu_graph_eval(const WuGraph*g,int idx,float t){
 if(idx<0||idx>=g->n)return 0;
 const WuNode*n=&g->nodes[idx];
 switch(n->op){
  case WU_NODE_ADD: return wu_graph_eval(g,n->in[0],t)+wu_graph_eval(g,n->in[1],t);
  case WU_NODE_MUL: return wu_graph_eval(g,n->in[0],t)*wu_graph_eval(g,n->in[1],t);
  case WU_NODE_SIN: {float v=wu_graph_eval(g,n->in[0],t)+t;
    float s=v; /* range-reduce */ while(s>3.14159265f)s-=6.2831853f; while(s<-3.14159265f)s+=6.2831853f;
    return s-s*s*s/6+s*s*s*s*s/120;}
  case WU_NODE_CLAMP: {float v=wu_graph_eval(g,n->in[0],t);
    return v<-n->value?-n->value:(v>n->value?n->value:v);}
  default: return n->value;
 }
}
#endif
