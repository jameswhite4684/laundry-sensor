#include <cstdio>
#include <cstring>
#include <cstddef>
#define REVOKED_DEVICE_IDS { "2b7f90", "a11ce3" }
static bool isRevoked(const char* id){
  static const char* const k[] = REVOKED_DEVICE_IDS;
  const size_t n=sizeof(k)/sizeof(k[0]);
  for(size_t i=0;i<n;++i){ if(k[i]&&k[i][0]&&strcmp(k[i],id)==0) return true; }
  return false;
}
#define EMPTY_LIST { "" }
static bool isRevokedEmpty(const char* id){
  static const char* const k[] = EMPTY_LIST;
  const size_t n=sizeof(k)/sizeof(k[0]);
  for(size_t i=0;i<n;++i){ if(k[i]&&k[i][0]&&strcmp(k[i],id)==0) return true; }
  return false;
}
int f=0;
void t(bool got,bool want,const char* what){bool ok=got==want;printf("  [%s] %s\n",ok?"PASS":"FAIL",what);if(!ok)++f;}
int main(){
  t(isRevoked("2b7f90"),true,"first listed id is revoked");
  t(isRevoked("a11ce3"),true,"second listed id is revoked");
  t(isRevoked("ffffff"),false,"unlisted id is not revoked");
  t(isRevoked(""),false,"empty id does not match the sentinel");
  t(isRevoked("2b7f9"),false,"prefix of a revoked id does not match");
  t(isRevoked("2b7f900"),false,"superstring of a revoked id does not match");
  t(isRevokedEmpty("2b7f90"),false,"empty list revokes nothing");
  t(isRevokedEmpty(""),false,"empty list, empty id, no match");
  printf("\n  %s (%d failures)\n",f?"FAILED":"ALL PASSED",f);
  return f?1:0;
}
