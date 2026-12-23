import subprocess,time,json,os
K=5.0; LEN=14.2; env=dict(os.environ,AETH_SLOWMO=str(K),AETH_ZOOM='2')
def sh(*a): return subprocess.run(a,capture_output=True,text=True).stdout.strip()
app=subprocess.Popen([env['APP']],env=env)
for _ in range(400):
    w=sh('xdotool','search','--name','^AETH$').split()
    if w: break
    time.sleep(.03)
sh('xdotool','windowmove',w[-1],'0','0')
ff=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','x11grab','-draw_mouse','0','-framerate','12','-video_size','2472x1440','-i',env['DISPLAY'],'-t',str(LEN*K),'-c:v','libx264','-preset','ultrafast','-crf','6','launcher2_raw.mkv'])
t0=time.time()
# time, x, y (window points), 0 | 1 click | 2 wheel down | 3 wheel up
P=[(0,900,640,0),(1.9,900,640,0),(2.6,110,205,0),(2.7,110,205,1),(3.1,110,205,0),(4.0,820,430,0)]
P+=[(4.4+i*.09,820,430,2) for i in range(10)]+[(6.4+i*.09,820,430,3) for i in range(10)]
P+=[(7.4,820,430,0),(8.0,659,432,0),(8.1,659,432,1),(8.5,659,440,0),(9.2,820,470,0),(10.9,820,470,0)]+[(11.0+i*.08,820,470,2) for i in range(16)]+[(12.6,700,560,0),(14.2,712,566,0)]
json.dump(P,open('cursor2.json','w')); e=lambda x:x*x*x*(x*(x*6-15)+10); done=set()
while True:
    v=(time.time()-t0)/K
    if v>=LEN: break
    i=max(j for j in range(len(P)) if P[j][0]<=v); a=P[i]; b=P[min(i+1,len(P)-1)]
    u=e(min(1,(v-a[0])/max(1e-6,b[0]-a[0]))); sh('xdotool','mousemove',str(int((a[1]+(b[1]-a[1])*u)*2)),str(min(1439,int((a[2]+(b[2]-a[2])*u)*2))))
    for j in range(i+1):
        if P[j][3] and j not in done: done.add(j); sh('xdotool','click',{1:'1',2:'5',3:'4'}[P[j][3]])
    time.sleep(.03)
ff.wait(); app.terminate()
