#include <stdio.h>
#include <stdint.h>
/* rotina 1: retorna 42  (mov eax,42; ret) */
static unsigned char r1[]={0xB8,42,0,0,0,0xC3};
/* rotina 2: retorna argumento+1 (lea eax,[rdi+1]; ret) */
static unsigned char r2[]={0x8D,0x47,0x01,0xC3};
int main(void){
  FILE*f=fopen("sistema.qos","wb");
  uint64_t len;
  len=sizeof r1; fwrite(&len,8,1,f); fwrite(r1,1,len,f);
  len=sizeof r2; fwrite(&len,8,1,f); fwrite(r2,1,len,f);
  len=0; fwrite(&len,8,1,f); /* len zero encerra */
  fclose(f);
  printf("sistema.qos gerado: 2 rotinas + len zero\n");
  return 0;
}
