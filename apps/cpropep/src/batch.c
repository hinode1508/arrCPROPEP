/* Batch frontend for CPROPEP, GPL-2.0. Core authors: see upstream headers. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <errno.h>
#include <limits.h>
#include <thermo/load.h>
#include <thermo/thermo.h>
#include <cpropep/equilibrium.h>
#include <cpropep/performance.h>
#include <cpropep/print.h>
#include <cpropep/const.h>

#define LINE 16384
#define COLS 7
static const char *header="case_id,mode,pressure_atm,temperature_K,exit_type,exit_value,components";
static char *trim(char *s){char *e;while(isspace((unsigned char)*s))s++;e=s+strlen(s);while(e>s&&isspace((unsigned char)e[-1]))*--e=0;return s;}
static int number(const char *s,double *v){char *e;errno=0;*v=strtod(s,&e);return e!=s && !*e && !errno && isfinite(*v);}
static int split(char *s,char sep,char **fields,int n){int i;for(i=0;i<n;i++){char *p=strchr(s,sep);fields[i]=s;if(i==n-1)return p==NULL;if(!p)return 0;*p=0;s=p+1;}return 0;}
static int parse_components(char *s,equilibrium_t *e){
  int used[MAX_COMP], count=0; char *part=s;
  while(part && *part){
    char *next=strchr(part,';'),*f[3],*end;long id;double val,mw;
    if(next)*next++=0;
    if(!split(part,':',f,3)||count>=MAX_COMP)return 0;
    errno=0;id=strtol(trim(f[0]),&end,10);
    if(*end||end==trim(f[0])||errno||id<0||id>SHRT_MAX||(unsigned long)id>=num_propellant)return 0;
    if(!number(trim(f[1]),&val)||val<=0)return 0;
    for(int i=0;i<count;i++)if(used[i]==id)return 0;
    if(!strcmp(trim(f[2]),"g")){mw=propellant_molar_mass((int)id);if(!isfinite(mw)||mw<=0)return 0;val/=mw;}
    else if(strcmp(trim(f[2]),"m"))return 0;
    if(!isfinite(val)||val<=0)return 0;
    add_in_propellant(e,(int)id,val);used[count++]=(int)id;
    if(next && !*next)return 0;
    part=next;
  }
  return count>0;
}
static int valid_id(const char *s){if(!*s)return 0;for(;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='_'&&*s!='-'&&*s!='.')return 0;return 1;}
static void csv_string(FILE *f,const char *s){fputc('"',f);for(;*s;s++){if(*s=='"')fputc('"',f);fputc(*s,f);}fputc('"',f);}
static int finite_state(const equilibrium_t *e){const equilib_prop_t *p=&e->properties;return isfinite(p->T)&&p->T>0&&isfinite(p->P)&&p->P>0&&isfinite(p->M)&&p->M>0&&isfinite(p->H)&&isfinite(p->Cp)&&isfinite(p->Isex);}
static void num(FILE *f,double v){if(isfinite(v))fprintf(f,"%.12g",v);}
static void col(FILE *f,double v){fputc(',',f);num(f,v);}
static void output_row(FILE *f,long row,const char *id,const char *mode,const char *status,int rc,const char *station,const equilibrium_t *e,int perf){
  fprintf(f,"%ld,",row);csv_string(f,id);fputc(',',f);csv_string(f,mode);fprintf(f,",%s,%d,%s",status,rc,station);
  if(e){const equilib_prop_t *p=&e->properties;const performance_prop_t *r=&e->performance;
    col(f,p->P);col(f,p->P*1.01325);col(f,p->T);col(f,p->M);col(f,p->H);col(f,p->U);col(f,p->G);col(f,p->S);col(f,p->Cp);col(f,p->Cv);col(f,p->Isex);
    if(perf){col(f,r->ae_at);col(f,r->cstar);col(f,r->cf);col(f,r->Isp);col(f,r->Ivac);col(f,r->Isp/Ge);col(f,r->Ivac/Ge);}else for(int i=0;i<7;i++)fputc(',',f);
  }else for(int i=0;i<18;i++)fputc(',',f);
  fputc('\n',f);
}
static void species_rows(FILE *f,long row,const char *id,const char *mode,const char *station,const equilibrium_t *e){
  double total=0;for(int phase=0;phase<STATE_LAST;phase++)for(int j=0;j<e->product.n[phase];j++)total+=e->product.coef[phase][j];
  if(!(total>0)||!isfinite(total))return;
  for(int phase=0;phase<STATE_LAST;phase++)for(int j=0;j<e->product.n[phase];j++){
    double v=e->product.coef[phase][j];int sp=e->product.species[phase][j];if(!(v>0)||!isfinite(v)||sp<0||(unsigned long)sp>=num_thermo)continue;
    fprintf(f,"%ld,",row);csv_string(f,id);fputc(',',f);csv_string(f,mode);fprintf(f,",%s,%s,%d,",station,phase==GAS?"gas":"condensed",sp);csv_string(f,thermo_list[sp].name);col(f,v);col(f,v/total);fputc('\n',f);
  }
}
int main(int argc,char **argv){
  if(argc!=7){fprintf(stderr,"Usage: %s thermo.dat propellant.dat cases.csv results.csv species.csv diagnostics.log\n",argv[0]);return 2;}
  FILE *in=fopen(argv[3],"r"),*out=NULL,*species=NULL,*log=NULL;char buf[LINE];long row=0,ok=0,bad=0,warn=0;
  if(!in){perror(argv[3]);return 2;}
  if(!fgets(buf,sizeof buf,in)){fclose(in);return 2;}
  char *h=trim(buf);if(strlen(h)>=3&&(unsigned char)h[0]==0xef&&(unsigned char)h[1]==0xbb&&(unsigned char)h[2]==0xbf)h+=3;
  if(strcmp(h,header)){fprintf(stderr,"Invalid CSV header; expected:\n%s\n",header);fclose(in);return 2;}
  for(int i=1;i<7;i++)for(int j=(i<4?4:i+1);j<7;j++)if(!strcmp(argv[i],argv[j])){fprintf(stderr,"Input/output paths must be distinct\n");fclose(in);return 2;}
  out=fopen(argv[4],"w");species=fopen(argv[5],"w");log=fopen(argv[6],"w");if(!out||!species||!log){perror("output");return 2;}
  outputfile=log;errorfile=log;global_verbose=0;
  if(load_thermo(argv[1])<0||load_propellant(argv[2])<0){fprintf(stderr,"Database load failed\n");return 2;}
  fprintf(out,"row,case_id,mode,status,solver_code,station,P_atm,P_bar,T_K,molar_mass_g_mol,H_kJ_kg,U_kJ_kg,G_kJ_kg,S_kJ_kgK,Cp_kJ_kgK,Cv_kJ_kgK,gamma,Ae_At,cstar_m_s,Cf,Isp_m_s,Ivac_m_s,Isp_s,Ivac_s\n");
  fprintf(species,"row,case_id,mode,station,phase,species_id,species,mol_per_g,total_mole_fraction\n");
  while(fgets(buf,sizeof buf,in)){
    char *f[COLS],*s=trim(buf);double p=0,T=0,x=0;int rc=-100,perf=0,n=1;exit_condition_t et=PRESSURE;const char *station[]={"chamber","throat","exit"};const char *id="",*mode="";equilibrium_t e[3];row++;
    if(!strchr(buf,'\n')&&!feof(in)&&strlen(buf)>=LINE-1){int ch;while((ch=fgetc(in))!=EOF&&ch!='\n');fprintf(log,"row %ld: too long\n",row);output_row(out,row,"","","ERROR",rc,"",NULL,0);bad++;continue;}
    if(!*s||*s=='#')continue;
    memset(e,0,sizeof e);for(int i=0;i<3;i++)initialize_equilibrium(e+i);
    if(!split(s,',',f,COLS))goto invalid;
    for(int i=0;i<COLS;i++)f[i]=trim(f[i]);
    id=f[0];mode=f[1];if(!valid_id(id)||!number(f[2],&p)||p<=0)goto invalid;
    if(!strcmp(mode,"TP")){if(!number(f[3],&T)||T<=0||*f[4]||*f[5])goto invalid;}
    else if(!strcmp(mode,"HP")){if(*f[3]||*f[4]||*f[5])goto invalid;}
    else if(!strcmp(mode,"FR")||!strcmp(mode,"EQ")){
      perf=1;n=3;if(*f[3]||!number(f[5],&x)||x<=0)goto invalid;
      if(!strcmp(f[4],"pressure_atm")){et=PRESSURE;if(x>=p)goto invalid;}
      else if(!strcmp(f[4],"supersonic_area_ratio")){et=SUPERSONIC_AREA_RATIO;if(x<1)goto invalid;}
      else if(!strcmp(f[4],"subsonic_area_ratio")){et=SUBSONIC_AREA_RATIO;if(x<1)goto invalid;}
      else goto invalid;
    }else goto invalid;
    if(!parse_components(f[6],e))goto invalid;
    fprintf(log,"\n=== row %ld %s %s ===\n",row,id,mode);
    fflush(log);long log_start=ftell(log);
    e->properties.P=p;e->properties.T=T;compute_density(&e->propellant);
    rc=list_element(e);if(rc<=0)goto failed;rc=list_product(e);if(rc<0||e->product.n[GAS]<=0)goto failed;
    rc=equilibrium(e,!strcmp(mode,"TP")?TP:HP);if(rc<0)goto failed;
    if(perf){rc=!strcmp(mode,"FR")?frozen_performance(e,et,x):shifting_performance(e,et,x);if(rc<0)goto failed;}
    for(int i=0;i<n;i++)if(!finite_state(e+i)){rc=-101;goto failed;}
    if(perf)for(int i=1;i<n;i++)if(!isfinite(e[i].performance.Isp)||!isfinite(e[i].performance.Ivac)||!isfinite(e[i].performance.cstar)||!isfinite(e[i].performance.cf)||!isfinite(e[i].performance.ae_at)){rc=-101;goto failed;}
    fflush(log);long log_end=ftell(log);const char *status=log_end>log_start?"CHECK_LOG":"OK";
    if(log_end>log_start)warn++;else ok++;
    for(int i=0;i<n;i++){output_row(out,row,id,mode,status,rc,station[i],e+i,perf&&i>0);species_rows(species,row,id,mode,station[i],e+i);}continue;
invalid: fprintf(log,"row %ld: invalid CSV input\n",row);rc=-100;
failed: if(rc>=0)rc=-101;fprintf(log,"row %ld: failed code %d\n",row,rc);output_row(out,row,id,mode,"ERROR",rc,"",NULL,0);bad++;
  }
  int io_error=ferror(in)||ferror(out)||ferror(species)||ferror(log);fclose(in);if(fclose(out))io_error=1;if(fclose(species))io_error=1;if(fclose(log))io_error=1;free(propellant_list);free(thermo_list);
  fprintf(stderr,"Finished: OK=%ld CHECK_LOG=%ld ERROR=%ld\n",ok,warn,bad);return io_error?2:bad?1:0;
}
