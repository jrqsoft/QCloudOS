#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
/* MOTOR PRINCIPAL: fica residente, descritor da tabela nele.
   Arquivinho de comandos emendado: [len][opcode][argumento]...
   len zero encerra. O motor busca, executa, solta na tela. */
enum { OP_ECO=1, OP_SOMA=2, OP_PRINTF=3 };
static long fn_eco(long a){ return a; }
static long fn_soma(long a){ return a+a; }
static long fn_printf(long a){ printf("printf do motor: %ld\n",a); return 0; }
/* descritor da tabela: opcode -> comeco da funcao */
typedef long (*fn_t)(long);
static fn_t tabela[]={0,fn_eco,fn_soma,fn_printf};
int main(void){
  FILE*f=fopen("comandos.qos","rb");
  uint64_t len; long executados=0; long ultimo=0;
  struct timespec t0,t1; clock_gettime(CLOCK_MONOTONIC,&t0);
  while(fread(&len,8,1,f)==1 && len>0){
    unsigned char buf[256]; fread(buf,1,len,f);
    unsigned char op=buf[0]; long arg; memcpy(&arg,buf+1,8);
    ultimo=tabela[op](arg); executados++;
  }
  fclose(f);
  clock_gettime(CLOCK_MONOTONIC,&t1);
  double ms=(t1.tv_sec-t0.tv_sec)*1e3+(t1.tv_nsec-t0.tv_nsec)/1e6;
  printf("comandos executados: %ld em %.2f ms (ultimo retorno %ld)\n",executados,ms,ultimo);
  return 0;
}
