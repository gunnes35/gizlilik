set -e
A=$1; ARCH=$2; T=/home/claude/tools; mkdir -p b-$A; cd b-$A
DEC=aac,aac_latm,ac3,eac3,alac,als,ape,atrac1,atrac3,atrac3al,atrac3p,atrac3pal,atrac9,cook,dca,dsd_lsbf,dsd_lsbf_planar,dsd_msbf,dsd_msbf_planar,dst,flac,g723_1,g729,gsm,gsm_ms,ilbc,mace3,mace6,mlp,mp1float,mp2float,mp3float,mp3adufloat,mp3on4float,mpc7,mpc8,nellymoser,opus,qcelp,qdm2,qdmc,ra_144,ra_288,ralf,shorten,sipr,speex,tak,truehd,truespeech,tta,twinvq,vorbis,wavpack,wmalossless,wmapro,wmav1,wmav2,wmavoice,xma1,xma2,bonk,osq,amrnb,amrwb,hca,wavarc,adpcm_ms,adpcm_ima_wav,adpcm_ima_qt,adpcm_yamaha,adpcm_adx,adpcm_g722,adpcm_g726,adpcm_swf,'pcm_*'
DEM=aa,aac,ac3,eac3,act,adx,aiff,amr,ape,asf,ast,au,avi,caf,dsf,dts,dtshd,flac,flv,gsm,hca,iff,matroska,mlp,mov,mp3,mpc,mpc8,mpegts,mpegps,nut,ogg,oma,qcp,rm,shorten,sox,tak,truehd,tta,voc,vqf,w64,wav,wavarc,wv,xwma,bonk,osq
../src/configure --cc=$T/$A-cc --ld=$T/$A-cc --ar=$T/zar --ranlib=$T/zranlib --strip=true --enable-cross-compile --target-os=linux --arch=$ARCH $3 \
 --disable-everything --disable-programs --disable-doc --disable-autodetect --disable-network --disable-avdevice --disable-avfilter --disable-swscale --disable-postproc --disable-pthreads --disable-debug --enable-small --extra-cflags="-ffunction-sections -fdata-sections -fno-sanitize=undefined" $4 --disable-runtime-cpudetect \
 --enable-decoder="$DEC" --enable-demuxer=$DEM --enable-parser=aac,aac_latm,ac3,dca,flac,mlp,mpegaudio,opus,vorbis,tak,gsm,cook,sipr,g729,xma,amr,adx,dolby_e >cfg.log 2>&1 || { tail -5 cfg.log; tail -20 ffbuild/config.log; exit 1; }
make -j2 >mk.log 2>&1 || { grep -m5 -i error mk.log; exit 1; }
$T/$A-cc -Os -fno-sanitize=undefined -ffunction-sections -fdata-sections -I. -I../src ../dec.c -o dec -static -s -Wl,--gc-sections -Wl,-z,max-page-size=16384 libavformat/libavformat.a libavcodec/libavcodec.a libswresample/libswresample.a libavutil/libavutil.a -lm
ls -l dec; file dec
