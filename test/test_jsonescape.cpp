#include <cstdio>
#include <cstring>
#include <string>
static std::string jsonEscape(const std::string& in) {
  std::string out;
  for (size_t i = 0; i < in.length(); ++i) {
    const unsigned char c = (unsigned char)in[i];
    if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
    else if (c < 0x20 || c == 0x7f) { char e[7]; snprintf(e,sizeof(e),"\\u%04x",c); out += e; }
    else if (c < 0x80) { out += (char)c; }
  }
  return out;
}
int fails=0;
void t(const std::string& in, const std::string& want, const char* what){
  std::string got=jsonEscape(in);
  bool ok = got==want;
  printf("  [%s] %-38s -> %s\n", ok?"PASS":"FAIL", what, got.c_str());
  if(!ok){printf("        wanted: %s\n", want.c_str()); ++fails;}
}
int main(){
  t("MyNetwork","MyNetwork","plain SSID");
  t("say \"hi\"","say \\\"hi\\\"","embedded quote");
  t("back\\slash","back\\\\slash","embedded backslash");
  t("evil\",\"r\":0,\"x\":\"","evil\\\",\\\"r\\\":0,\\\"x\\\":\\\"","JSON structure injection");
  t("line\nbreak","line\\u000abreak","raw newline (old code let this through)");
  t("tab\there","tab\\u0009here","raw tab");
  t(std::string("nul\0byte",8),"nul\\u0000byte","embedded NUL");
  t("caf\xc3\xa9","caf","non-ASCII dropped, no partial UTF-8");
  t("\x7f","\\u007f","DEL character");
  printf("\n  %s (%d failures)\n", fails?"FAILED":"ALL PASSED", fails);
  return fails?1:0;
}
