#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "foundation/memory.h"
#include "foundation/utf8.h"
#include "foundation/string_builder.h"
#include "highlighting/posix_regex.h"
static char **read_lines(const char *path, int *count) {
  FILE *f=fopen(path,"rb"); char buf[100000]; char **l=NULL; int n=0;
  while (fgets(buf,sizeof buf,f)) { size_t k=strlen(buf); while(k&&(buf[k-1]=='\n'||buf[k-1]=='\r')) buf[--k]=0; l=realloc(l,sizeof(char*)*(n+1)); l[n++]=mem_strdup(buf);} fclose(f); *count=n; return l; }
int main(int argc,char**argv){ int np,nl; char**pats=read_lines(argv[1],&np); char**lines=read_lines(argv[2],&nl);
  int **cps=malloc(sizeof(int*)*nl); int *lens=malloc(sizeof(int)*nl); for(int i=0;i<nl;i++) cps[i]=utf8_code_points(lines[i],&lens[i]);
  FILE*o=fopen(argv[3],"w");
  for(int p=0;p<np;p++){ Regex*re=posix_regex_compile(pats[p]+1,pats[p][0]=='1'); if(!re){fprintf(o,"p%d FAIL\n",p);continue;}
    int paint=regex_group_number(re,"paint"); RegexMatch m; regex_match_init(&m,re);
    for(int l=0;l<nl;l++){ StringBuilder sb; sb_init(&sb); int pos=0;
      while(pos<=lens[l]){ if(!regex_match(re,cps[l],lens[l],pos,&m)) { if(m.timed_out) sb_append(&sb," TIMEOUT"); break;}
        int s=regex_match_start(&m,0), e=regex_match_end(&m,0); sb_append_format(&sb," %d:%d",s,e-s);
        if(paint>=0&&regex_match_found(&m,paint)) sb_append_format(&sb,"/%d:%d",regex_match_start(&m,paint),regex_match_end(&m,paint)-regex_match_start(&m,paint));
        pos = e>s? e : s+1; }
      if(sb.length) fprintf(o,"p%d l%d:%s\n",p,l,sb_text(&sb)); sb_free(&sb);}
    regex_match_free(&m); regex_free(re);}
  fclose(o); return 0;}
