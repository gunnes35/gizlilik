/* Tını kod çözücü: stdin'deki (aranabilir) dosyayı 16-bit stereo PCM olarak stdout'a yazar.
   Kullanım: dec <başlangıç_ms> [probe | tablo_dosyası anahtar]  — ilk satır sekmeyle ayrılmış bilgi başlığıdır. */
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
#include "libswresample/swresample.h"
#include "idx.h"
static int rd(void*o,uint8_t*b,int n){ ssize_t r=read(0,b,n); return r>0?(int)r:(r==0?AVERROR_EOF:AVERROR(errno)); }
static int64_t sk(void*o,int64_t p,int w){
  if(w&AVSEEK_SIZE){struct stat s; return fstat(0,&s)?-1:s.st_size;}
  return lseek(0,p,w&3); }
static void wr(const uint8_t*b,size_t n){ while(n){ ssize_t r=write(1,b,n); if(r<=0) _exit(0); b+=r;n-=r; } }
static void tag(AVFormatContext*f,AVStream*s,const char*k,char*o,int n){
  AVDictionaryEntry*e=av_dict_get(f->metadata,k,0,0); if(!e) e=av_dict_get(s->metadata,k,0,0);
  snprintf(o,n,"%s",e?e->value:""); for(char*c=o;*c;c++) if((unsigned char)*c<32)*c=' '; }
int main(int c,char**v){
  int64_t start=c>1?atoll(v[1]):0; int probe=c==3;
  av_log_set_level(AV_LOG_QUIET);
  AVFormatContext*f=avformat_alloc_context();
  f->pb=avio_alloc_context(av_malloc(65536),65536,0,0,rd,0,sk);
  if(avformat_open_input(&f,"",0,0)<0) return 2;
  if(avformat_find_stream_info(f,0)<0) return 3;
  const AVCodec*d=0; int si=av_find_best_stream(f,AVMEDIA_TYPE_AUDIO,-1,-1,&d,0);
  if(si<0||!d) return 4;
  for(unsigned i=0;i<f->nb_streams;i++) if((int)i!=si) f->streams[i]->discard=AVDISCARD_ALL;
  AVStream*s=f->streams[si]; AVCodecContext*x=avcodec_alloc_context3(d);
  avcodec_parameters_to_context(x,s->codecpar); x->pkt_timebase=s->time_base;
  if(avcodec_open2(x,d,0)<0) return 5;
  int in=x->sample_rate; if(in<=0) return 6;
  int out=in<=48000?(in<8000?8000:in):(in%44100==0?44100:48000);
  struct stat fs; int64_t sz=fstat(0,&fs)?0:fs.st_size;
  char t[512],a[512],b[512]; tag(f,s,"title",t,512);tag(f,s,"artist",a,512);tag(f,s,"album",b,512);
  int64_t dur=f->duration>0?f->duration/1000:0; int64_t br=f->bit_rate>0?f->bit_rate:x->bit_rate;
  int64_t st=f->start_time!=AV_NOPTS_VALUE?f->start_time:0;
  Idx ix={0}; int useix=0;
  if(!probe&&idx_needed(f)){
    /* tablo ilk çalışta çıkarılır, sonraki atlamalar dosyadan okur */
    FILE*t=c>3?fopen(v[2],"rb"):0; char k[256]={0}; int32_t n=0;
    if(t){ if(fread(k,1,256,t)==256&&!strncmp(k,v[3],255)&&fread(&n,4,1,t)==1&&fread(&ix.total,8,1,t)==1&&n>1&&n<50000000){ ix.pos=malloc(n*8LL); ix.us=malloc(n*8LL); if(ix.pos&&ix.us&&fread(ix.pos,8,n,t)==(size_t)n&&fread(ix.us,8,n,t)==(size_t)n) ix.n=n; else idx_free(&ix); } fclose(t); }
    if(!ix.n&&idx_build(&ix,f,si,0)&&c>3){ char tmp[1100]; snprintf(tmp,1100,"%s.%d",v[2],(int)getpid()); t=fopen(tmp,"wb");
      if(t){ memset(k,0,256); strncpy(k,v[3],255); n=ix.n; int ok=fwrite(k,1,256,t)==256&&fwrite(&n,4,1,t)==1&&fwrite(&ix.total,8,1,t)==1&&fwrite(ix.pos,8,n,t)==(size_t)n&&fwrite(ix.us,8,n,t)==(size_t)n; ok=!fclose(t)&&ok; if(!ok||rename(tmp,v[2])) unlink(tmp); } }
    if(ix.n){ useix=1; dur=ix.total/1000; if(dur>0&&sz>0) br=sz*8000/dur; st=0; if(start>=dur&&dur>300) start=dur-300; if(idx_seek(&ix,f,si,start*1000)<0) av_seek_frame(f,si,0,AVSEEK_FLAG_BYTE); }
    else av_seek_frame(f,-1,0,AVSEEK_FLAG_BACKWARD);
  }
  printf("%lld\t%d\t%d\t%d\t%s\t%lld\t%s\t%s\t%s\n",(long long)dur,out,in,x->ch_layout.nb_channels,d->name,(long long)br/1000,t,a,b);
  fflush(stdout); if(probe) return 0;
  int nosk=0; if(start>0&&!useix) nosk=av_seek_frame(f,-1,st+start*1000,AVSEEK_FLAG_BACKWARD)<0;
  int64_t cnt=0;
  SwrContext*w=0; AVChannelLayout ol=AV_CHANNEL_LAYOUT_STEREO,cur={0}; int cf=-1,cr=0;
  AVPacket*p=av_packet_alloc(); AVFrame*r=av_frame_alloc(); uint8_t*buf=0; int cap=0; int eof=0; long total=0; int bad=0;
  while(!eof){
    int e=av_read_frame(f,p);
    if(e<0){ eof=1; avcodec_send_packet(x,0);} else {
      if(p->stream_index!=si){av_packet_unref(p);continue;}
      if(useix) idx_stamp(&ix,s,p);
      e=avcodec_send_packet(x,p); av_packet_unref(p); if(e<0&&e!=AVERROR(EAGAIN)){ if(++bad>2000) break; continue; } }
    while(avcodec_receive_frame(x,r)>=0){
      if(start>0&&(nosk||r->best_effort_timestamp!=AV_NOPTS_VALUE)){
        /* biçim atlamayı desteklemiyorsa baştan çözülüp sayılarak ilerlenir */
        cnt+=r->nb_samples*1000000LL/r->sample_rate;
        int64_t us=nosk?cnt:av_rescale_q(r->best_effort_timestamp,s->time_base,AV_TIME_BASE_Q)-st+r->nb_samples*1000000LL/r->sample_rate;
        if(us<start*1000){av_frame_unref(r);continue;} start=0; }
      if(!w||cf!=r->format||cr!=r->sample_rate||av_channel_layout_compare(&cur,&r->ch_layout)){
        swr_free(&w); av_channel_layout_uninit(&cur); av_channel_layout_copy(&cur,&r->ch_layout); cf=r->format;cr=r->sample_rate;
        AVChannelLayout il={0};
        if(cur.order==AV_CHANNEL_ORDER_UNSPEC) av_channel_layout_default(&il,cur.nb_channels); else av_channel_layout_copy(&il,&cur);
        r->ch_layout.order==AV_CHANNEL_ORDER_UNSPEC?(void)0:(void)0;
        if(swr_alloc_set_opts2(&w,&ol,AV_SAMPLE_FMT_S16,out,&il,cf,cr,0,0)<0||swr_init(w)<0) return 7; }
      int n=swr_get_out_samples(w,r->nb_samples); if(n*4>cap){cap=n*4+4096; buf=av_realloc(buf,cap);}
      n=swr_convert(w,&buf,n,(const uint8_t**)r->extended_data,r->nb_samples);
      if(n>0){wr(buf,(size_t)n*4); total+=n;} av_frame_unref(r); } }
  if(w){ int n=swr_get_out_samples(w,0); if(n>0){ if(n*4>cap){cap=n*4;buf=av_realloc(buf,cap);} n=swr_convert(w,&buf,n,0,0); if(n>0)wr(buf,(size_t)n*4);} }
  return total||c>1&&atoll(v[1])>0?0:8; }
