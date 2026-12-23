import sherpa_onnx as so,soundfile as sf,numpy as np,json
D=__import__('os').environ['WORK']+'/'; M=D+'tts/sherpa-onnx-small-zipformer-ru-2024-09-18/'
r=so.OfflineRecognizer.from_transducer(encoder=M+'encoder.int8.onnx',decoder=M+'decoder.onnx',joiner=M+'joiner.int8.onnx',tokens=M+'tokens.txt',num_threads=4)
x,sr=sf.read(D+'user.wav',dtype='float32'); m=x.mean(1); h=480; e=np.array([np.sqrt((m[i:i+h]**2).mean()) for i in range(0,len(m)-h,h)]); th=e.max()*.03; on=e>th; print('noise floor dB',20*np.log10(np.percentile(e,5)+1e-9),'max',20*np.log10(e.max()))
seg=[];i=0
while i<len(on):
    if on[i]:
        j=i;g=0
        while j<len(on) and g<22: g=0 if on[j] else g+1; j+=1
        seg.append([i*.01,(j-g)*.01]); i=j
    else: i+=1
out=[]
for a,b in seg:
    if b-a<.08: continue
    y=m[int(max(0,a-.12)*sr):int((b+.15)*sr)]; s=r.create_stream(); s.accept_waveform(sr,np.concatenate([y,np.zeros(9600,'f')])); r.decode_stream(s); w=[]; o=max(0,a-.12)
    for t,ts in zip(s.result.tokens,s.result.timestamps):
        if t.startswith(('▁',' ')) or not w: w.append([t.strip('▁ '),round(o+ts,2)])
        else: w[-1][0]+=t
    out.append([round(a,2),round(b,2),w]); print(round(a,2),round(b,2),' '.join(f'{q}@{t}' for q,t in w))
json.dump(out,open(D+'user.json','w'),ensure_ascii=False)
