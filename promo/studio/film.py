import subprocess,time,json,os,signal
K=5.0; env=dict(os.environ,AETH_SLOWMO=str(K),AETH_ZOOM='2')
def sh(*a): return subprocess.run(a,capture_output=True,text=True).stdout.strip()
app=subprocess.Popen([env['APP']],env=env)
for _ in range(200):
    w=sh('xdotool','search','--name','^AETH$').split()
    if w: break
    time.sleep(.03)
sh('xdotool','windowmove',w[-1],'0','0'); 
ff=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','x11grab','-draw_mouse','0','-framerate','12','-video_size','2472x1440','-i',env['DISPLAY'],'-t',str(9.6*K),'-c:v','libx264','-preset','ultrafast','-crf','6','launcher_raw.mkv'])
t0=time.time()
# virtual time, x, y (window points), click
P=[(0,980,790,0),(2.75,980,790,0),(3.35,1120,687,0),(3.45,1120,687,1),(3.75,1120,687,0),(4.35,820,470,0),(5.0,800,400,0),(5.5,560,420,0),(6.6,480,330,0),(7.0,110,206,0),(7.1,110,206,1),(7.4,110,206,0),(8.0,420,420,0),(9.6,500,440,0)]
json.dump(P,open('cursor.json','w'))
e=lambda x:x*x*x*(x*(x*6-15)+10)
done=set()
while True:
    v=(time.time()-t0)/K
    if v>=9.6: break
    i=max(j for j in range(len(P)) if P[j][0]<=v); a=P[i]; b=P[min(i+1,len(P)-1)]
    u=e(min(1,(v-a[0])/max(1e-6,b[0]-a[0]))); x=a[1]+(b[1]-a[1])*u; y=a[2]+(b[2]-a[2])*u
    sh('xdotool','mousemove',str(int(x*2)),str(min(1439,int(y*2))))
    if a[3] and i not in done: done.add(i); sh('xdotool','click','1')
    time.sleep(.04)
ff.wait(); app.terminate()
