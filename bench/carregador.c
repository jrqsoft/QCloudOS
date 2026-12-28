#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
typedef long (*rotina_t)(long);
int main(void){
  FILE*f=fopen("sistema.qos","rb");
  /* tabela de alocacao: comeco de cada rotina */
  rotina_t tabela[16]; int n=0;
  unsigned char *mem=mmap(NULL,65536,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
  unsigned char *p=mem;
  uint64_t len;
  while(fread(&len,8,1,f)==1 && len>0){
    fread(p,1,len,f);          /* fread traz pra memoria */
    tabela[n++]=(rotina_t)p;    /* tabelinha aponta o comeco */
    p+=len;
  }
  fclose(f);
  printf("rotinas na tabela: %d\n",n);
  printf("rotina 0 retornou: %ld\n", tabela[0](0));
  printf("rotina 1 retornou: %ld (41+1)\n", tabela[1](41));
  /* bancada: 1 milhao de chamadas pela tabela */
  struct timespec a,b; clock_gettime(CLOCK_MONOTONIC,&a);
  long soma=0;
  for(long i=0;i<1000000;i++) soma+=tabela[1](i);
  clock_gettime(CLOCK_MONOTONIC,&b);
  double ms=(b.tv_sec-a.tv_sec)*1e3+(b.tv_nsec-a.tv_nsec)/1e6;
  printf("1 milhao de chamadas: %.2f ms (soma=%ld)\n",ms,soma);
  return 0;
}
