"""Rebuild Flux Recall on a CUDA machine with PyTorch. No external data."""
import torch as t, math, random, json, struct, os
from torch import nn
import torch.nn.functional as F
t.manual_seed(71)
random.seed(71)
dev='cuda'
layers,d,h,kv,ff=6,192,6,2,512
head=d//h
words='the is . cat dog bird fox bear frog horse mouse duck fish wolf lion red blue green black white yellow pink brown gray purple orange gold'.split()
V=len(words)
def batch(B,count=3):
    animal=t.rand(B,12,device=dev).argsort(1)[:,:count]+3
    color=t.rand(B,12,device=dev).argsort(1)[:,:count]+15
    q=t.randint(count,(B,1),device=dev)
    z=animal*0
    facts=t.stack((animal,color),2).flatten(1)
    question=animal.gather(1,q)
    return t.cat((facts,question),1),color.gather(1,q)[:,0]
class Block(nn.Module):
    def __init__(self):
        super().__init__()
        self.input_layernorm=nn.RMSNorm(d,eps=1e-6)
        self.post_attention_layernorm=nn.RMSNorm(d,eps=1e-6)
        a=self.self_attn=nn.Module()
        a.q_proj=nn.Linear(d,d)
        a.k_proj=nn.Linear(d,head*kv)
        a.v_proj=nn.Linear(d,head*kv)
        a.o_proj=nn.Linear(d,d,bias=False)
        m=self.mlp=nn.Module()
        m.gate_proj=nn.Linear(d,ff,bias=False)
        m.up_proj=nn.Linear(d,ff,bias=False)
        m.down_proj=nn.Linear(ff,d,bias=False)
    def forward(self,x):
        b,n,_=x.shape
        a=self.self_attn
        z=self.input_layernorm(x)
        def split(y):return y.view(b,n,-1,head).transpose(1,2)
        def rope(y):
            l,r=split(y).chunk(2,-1)
            return t.cat([l*co[:n]-r*si[:n],r*co[:n]+l*si[:n]],-1).to(y.dtype)
        q=rope(a.q_proj(z))
        k=rope(a.k_proj(z)).repeat_interleave(h//kv,1)
        v=split(a.v_proj(z)).repeat_interleave(h//kv,1)
        mix=F.scaled_dot_product_attention(q,k,v,is_causal=True)
        x=x+a.o_proj(mix.transpose(1,2).reshape(b,n,d))
        z=self.post_attention_layernorm(x)
        m=self.mlp
        return x+m.down_proj(F.silu(m.gate_proj(z))*m.up_proj(z))
class Recall(nn.Module):
    def __init__(self):
        super().__init__()
        self.embed_tokens=nn.Embedding(V,d)
        nn.init.normal_(self.embed_tokens.weight,std=.04)
        self.layers=nn.ModuleList(Block() for i in range(layers))
        self.norm=nn.RMSNorm(d,eps=1e-6)
    def forward(self,ids):
        x=self.embed_tokens(ids)
        for index,layer in enumerate(self.layers):
            x=layer(x)
            if index==0:self.keys=self.norm(x[:,1::2])@self.embed_tokens.weight.T
        return self.norm(x[:,-1])@self.embed_tokens.weight.T
theta=t.arange(32,device=dev)[:,None]*1e6**(-t.arange(head//2,device=dev)*2./head)
co,si=theta.cos(),theta.sin()
net=Recall().to(dev)
for m in net.modules():
    if isinstance(m,nn.Linear):
        nn.init.normal_(m.weight,std=.014)
        if m.bias is not None: nn.init.zeros_(m.bias)
optimizer=t.optim.AdamW(net.parameters(),lr=.0004,fused=True)
def save():
    meta={}; chunks=[];offset=0
    for name,v in net.state_dict().items():
        a=v.detach().cpu().to(t.bfloat16).contiguous()
        raw=bytes(a.view(t.uint8).numpy())
        chunks.append(raw)
        meta['model.'+name]=dict(dtype='BF16',shape=list(a.shape),data_offsets=[offset,offset+len(raw)])
        offset+=len(raw)
    header=json.dumps(meta,separators=(',',':')).encode()
    header+=b' '*(-len(header)%8)
    with open('Recall.safetensors','wb') as f:
        f.write(struct.pack('<Q',len(header))+header)
        f.writelines(chunks)
for i in range(1200):
    x,y=batch(96,random.choice([2,3,3,4,5]))
    optimizer.zero_grad(set_to_none=True)
    with t.autocast(device_type='cuda',dtype=t.bfloat16):
        loss=F.cross_entropy(net(x),y)+.3*F.cross_entropy(net.keys.flatten(0,1),x[:,:-1:2].reshape(-1))
    loss.backward()
    t.nn.utils.clip_grad_norm_(net.parameters(),1.)
    optimizer.step()
    if i%50==0:
        with t.no_grad():
            acc=[]
            for c in [2,3,4]:
                x,y=batch(384,c)
                acc.append((net(x).argmax(-1)==y).float().mean().item())
            print(i,loss.item(),acc,flush=True)
            if min(acc)>.993:break
save()
net=net.to(t.bfloat16).float()
prompt='cat red dog blue bird green cat'
with t.no_grad():
    ids=t.tensor([[words.index(w) for w in prompt.split()]],device=dev)
    logits=net(ids)[0]
    print(prompt,words[logits.argmax().item()],logits.softmax(0).max().item())
    open('reference.txt','w').write(' '.join(map(str,logits.tolist())))
    for count in [2,3,4]:
        correct=0
        for i in range(8):
            x,y=batch(256,count)
            correct+=(net(x).argmax(-1)==y).sum().item()
        print('fresh',count,correct,'/2048')
