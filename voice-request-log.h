// Request-worker diagnostics: batch routine writes; flush notifications immediately.
static time_t request_log_last_flush;
static void request_log_tick(void){
 time_t now=time(NULL);
 if(logfile&&now!=request_log_last_flush){fflush(logfile);request_log_last_flush=now;}
}
static void logmsg(const char *fmt,...){
 char b[1024];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);
 if(logfile)fprintf(logfile,"%lld %s\n",(long long)time(NULL),b);
 if(!strncmp(b,"NOTE ",5)||strstr(b,"WORKER_STOP")||strstr(b,"PROFILE_MISMATCH")){
  if(logfile)fflush(logfile);
  klog_printf("[voice-request] %s\n",b);
 }
}
