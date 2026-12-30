import subprocess,os,sys
HP,LP,HK,LK,RUN,BL,U,D,L,R=1,0,8,11,2,10,4,5,6,7
S={'liukang':[((BL,),2,0),((BL,L),2,0),((BL,),1,0),((BL,U),2,0),((BL,),1,0),((BL,R),2,0),((BL,),1,0),((BL,D),3,0)],
 'sheeva':[((LK,),40,0),((LK,R),3,0),((LK,),2,0),((LK,D),3,0),((LK,),2,0),((LK,R),3,0)],
 'lao':[((RUN,),4,4),((RUN,),4,4),((BL,),4,4),((RUN,),4,0)],
 'robo1':[((D,),3,1),((R,),3,1),((L,),3,1),((RUN,),4,0)],
 'swat':[((R,),3,3),((R,),3,3),((R,),3,1),((HK,),4,0)],
 'tusk':[((LP,),3,1),((BL,),3,1),((HK,),4,0)],
 'indian':[((BL,),2,0),((BL,U),3,0),((BL,),3,0),((BL,U),3,0),((BL,),3,0),((BL,U),4,0)],
 'robo2':[((BL,),3,3),((BL,),3,3),((BL,),4,0)],
 'kano':[((L,),2,0),((R,),2,0),((BL,),4,0)],
 'jax':[((R,),3,3),((R,),3,1),((D,),3,1),((LP,),4,0)],
 'subzero':[((R,),3,1),((D,),3,1),((R,),3,1),((HP,),4,0)],
 'lia':[((L,),3,1),((D,),3,1),((L,),3,1),((LK,),4,0)],
 'smoke':[((L,),3,3),((L,),3,1),((D,),3,1),((LK,),4,0)],
 'sonya':[((D,),4,0),((D,RUN,LP,BL),6,0)]}
for w in (sys.argv[1:] or S):
    e=dict(os.environ,SEQ=','.join('+'.join(map(str,a))+':%d:%d'%(b,c) for a,b,c in S[w]),MT='900',FORCE=w,DELAY='20',EVERY='160')
    o=subprocess.run(['python3','/home/claude/work/play241.py',os.environ['ISO'],'v244','shang','0','M.','/tmp/p43/mo_'+w,'6000'],env=e,capture_output=True,text=True).stdout
    print(w,'MORPHED' if 'act 1' in o else 'no',[l.strip()[:200] for l in o.split('\n') if 'queue' in l][:1] if 'act 1' not in o else [l.split()[0] for l in o.split('\n') if 'act 1' in l][:3],flush=True)
