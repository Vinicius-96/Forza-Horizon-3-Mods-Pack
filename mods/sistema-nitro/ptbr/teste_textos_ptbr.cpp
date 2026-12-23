#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "nu_sql.h"
int main(){
    SetConsoleOutputCP(CP_UTF8);
    // decodificador
    const char *s="Série ação"; int i=0; unsigned c[16]; int n=0; while(s[i]) c[n++]=nu_utf8_next(s,&i);
    assert(n==10 && c[1]==0xE9 && c[8]==0xE3 && c[7]==0xE7);
    NuCfg cfg; memset(&cfg,0,sizeof cfg); cfg.seconds=60; cfg.tenths[1]=12; cfg.tenths[2]=14; cfg.tenths[3]=16;
    char tmp[100];
    for(unsigned k=NU_KEY_FIRST;k<=NU_KEY_LAST;k++){ const char*t=nu_key_text(k,tmp,&cfg); if(t){ assert(strlen(t)<96); printf("%#x: %s\n",k,t);} }
    puts("OK");
}
