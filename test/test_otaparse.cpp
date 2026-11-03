#include <cstdio>
#include <cstring>
#include <cstddef>
struct OtaRequest { char url[192]; char md5[33]; char version[16]; bool valid=false; };
static OtaRequest parseOtaCommand(const char* payload, size_t len) {
  OtaRequest r;
  if (!payload || len == 0 || len > 512) return r;
  auto field = [&](const char* key, char* dst, size_t dstLen) -> bool {
    char pat[24]; snprintf(pat,sizeof(pat),"\"%s\"",key);
    const char* p = strstr(payload,pat); if(!p) return false;
    p = strchr(p+strlen(pat),':'); if(!p) return false;
    p = strchr(p,'"'); if(!p) return false; ++p;
    const char* end = strchr(p,'"'); if(!end) return false;
    const size_t n=(size_t)(end-p); if(n==0||n>=dstLen) return false;
    memcpy(dst,p,n); dst[n]=0; return true;
  };
  if(!field("url",r.url,sizeof(r.url))) return r;
  if(!field("md5",r.md5,sizeof(r.md5))) return r;
  field("version",r.version,sizeof(r.version));
  const bool schemeOk=(strncmp(r.url,"http://",7)==0)||(strncmp(r.url,"https://",8)==0);
  if(!schemeOk) return r;
  for(const char* c=r.url;*c;++c){ if((unsigned char)*c<=0x20||(unsigned char)*c==0x7f) return r; }
  if(strlen(r.md5)!=32) return r;
  r.valid=true; return r;
}
int fails=0;
void t(const char* p,bool want,const char* what){
  OtaRequest r=parseOtaCommand(p,strlen(p));
  bool ok=(r.valid==want);
  printf("  [%s] %-46s %s\n",ok?"PASS":"FAIL",what,r.valid?"accepted":"rejected");
  if(!ok)++fails;
}
int main(){
  const char* good="{\"url\":\"http://10.0.0.5:8000/fw.bin\",\"md5\":\"0123456789abcdef0123456789abcdef\",\"version\":\"1.2.0\"}";
  t(good,true,"well-formed command");
  t("{\"url\":\"http://a/f.bin\",\"md5\":\"short\",\"version\":\"1\"}",false,"md5 wrong length");
  t("{\"url\":\"file:///etc/passwd\",\"md5\":\"0123456789abcdef0123456789abcdef\"}",false,"file:// scheme");
  t("{\"url\":\"ftp://x/f.bin\",\"md5\":\"0123456789abcdef0123456789abcdef\"}",false,"ftp:// scheme");
  t("{\"md5\":\"0123456789abcdef0123456789abcdef\"}",false,"missing url");
  t("{\"url\":\"http://a/f.bin\"}",false,"missing md5");
  t("",false,"empty payload");
  t("garbage",false,"not JSON at all");
  t("{\"url\":\"http://a b/f.bin\",\"md5\":\"0123456789abcdef0123456789abcdef\"}",false,"space in URL");
  t("{\"url\":\"http://a\nb/f.bin\",\"md5\":\"0123456789abcdef0123456789abcdef\"}",false,"newline in URL");
  t("{\"url\":\"https://ok/f.bin\",\"md5\":\"0123456789ABCDEF0123456789abcdef\"}",true,"https accepted");
  // oversized url must not overflow
  char big[700]; snprintf(big,sizeof(big),"{\"url\":\"http://%0500d/f.bin\",\"md5\":\"0123456789abcdef0123456789abcdef\"}",1);
  t(big,false,"oversized payload rejected");
  OtaRequest r=parseOtaCommand(good,strlen(good));
  printf("\n  parsed url=%s\n  parsed md5=%s\n  parsed ver=%s\n",r.url,r.md5,r.version);
  printf("\n  %s (%d failures)\n",fails?"FAILED":"ALL PASSED",fails);
  return fails?1:0;
}
