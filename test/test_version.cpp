#include <cstdio>
#include <cstdint>
static uint32_t v2n(const char* v){unsigned a=0,b=0,c=0;if(!v)return 0;if(sscanf(v,"%u.%u.%u",&a,&b,&c)<1)return 0;if(b>999)b=999;if(c>999)c=999;return a*1000000u+b*1000u+c;}
int f=0;void t(const char*a,const char*b,bool wantOlder){bool older=v2n(a)<v2n(b);bool ok=older==wantOlder;printf("  [%s] %-10s vs %-10s -> %s\n",ok?"PASS":"FAIL",a,b,older?"older":"not older");if(!ok)++f;}
int main(){t("1.1.0","1.2.0",true);t("1.2.0","1.1.0",false);t("1.2.0","1.2.0",false);t("0.9.9","1.0.0",true);t("2.0.0","1.99.99",false);t("1.10.0","1.9.0",false);t("garbage","1.0.0",true);printf("\n  %s (%d failures)\n",f?"FAILED":"ALL PASSED",f);return f?1:0;}
