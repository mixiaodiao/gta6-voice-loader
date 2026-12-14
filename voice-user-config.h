#pragma once
#include <stdio.h>
#include <string.h>
#include <ctype.h>
static unsigned request_enabled=7;
static const char voice_config_default[]="# 1=Chinese enabled; 0=original voice\npolice=1\nmain=1\nothers=1\n";
static int voice_config_parse(char *text,unsigned *mask){
 unsigned result=7;char *p=text;
 if(strlen(p)>=3&&!memcmp(p,"\xef\xbb\xbf",3))p+=3;
 while(*p){char *line=p;while(*p&&*p!='\n')p++;if(*p)*p++=0;
  char *comment=strpbrk(line,"#;");if(comment)*comment=0;
  while(isspace((unsigned char)*line))line++;
  char *end=line+strlen(line);while(end>line&&isspace((unsigned char)end[-1]))*--end=0;
  if(!*line)continue;
  char *eq=strchr(line,'=');if(!eq)return 0;*eq++=0;
  end=line+strlen(line);while(end>line&&isspace((unsigned char)end[-1]))*--end=0;
  while(isspace((unsigned char)*eq))eq++;
  unsigned bit=!strcmp(line,"police")?1:!strcmp(line,"main")?2:!strcmp(line,"others")?4:0;
  if(!bit||strlen(eq)!=1||(*eq!='0'&&*eq!='1'))return 0;
  if(*eq=='1')result|=bit;else result&=~bit;
 }*mask=result;return 1;
}
