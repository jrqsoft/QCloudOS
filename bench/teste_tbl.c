#include "jrq_motor_tbl.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
int main(void){
  printf("hdr=%zu entry=%zu\n",sizeof(jq_tbl_hdr_t),sizeof(jq_tbl_entry_t));
  assert(sizeof(jq_tbl_hdr_t)==32 && sizeof(jq_tbl_entry_t)==32);
  unsigned char buf[32+64]; memset(buf,0,sizeof buf);
  jq_tbl_hdr_t h={JQ_TBL_MAGIC,JQ_TBL_VERSION,0,2,sizeof buf,0};
  jq_tbl_entry_t e[2]; memset(e,0,sizeof e);
  e[0].packed=jq_pack_desc(JQ_TIER_L2|JQ_FLAG_RESIDENT,10786); e[0].opcode=1;
  e[1].packed=jq_pack_desc(JQ_TIER_RAM|JQ_FLAG_USER_CTX,42); e[1].opcode=2;
  memcpy(buf+32,e,sizeof e);
  h.checksum64=jq_fnv1a64(buf+32,sizeof e);
  memcpy(buf,&h,sizeof h);
  printf("root valida: %d\n",jq_validate_tbl_buffer(buf,sizeof buf,1));
  printf("user com L2 residente: %d (esperado -1 EPERM)\n",jq_validate_tbl_buffer(buf,sizeof buf,0));
  printf("size volta: %llu\n",(unsigned long long)jq_get_size(e[0].packed));
  buf[40]^=1;
  printf("corrompida: %d (esperado -74 EILSEQ)\n",jq_validate_tbl_buffer(buf,sizeof buf,1));
  return 0;
}
