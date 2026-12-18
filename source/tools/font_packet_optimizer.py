"""Encoder-only PackBits optimization under the existing bounded decoder.

The bit objective uses fixed Huffman lengths. A symbol-count penalty is tried
only if needed to preserve the original per-glyph decoder-call budget. Every
accepted stream must use no more packet bytes than the original greedy stream.
"""
def decode_packets(stream):
    out=bytearray();at=0
    while at<len(stream):
        control=stream[at];at+=1;count=(control&127)+1
        if control&128:
            assert at<len(stream)
            out.extend([stream[at]]*count);at+=1
        else:
            assert at+count<=len(stream)
            out.extend(stream[at:at+count]);at+=count
    return out

def packetize(raw,lengths,penalty=0):
    n=len(raw);cost=[0]*(n+1);symbols=[0]*(n+1);packets=[0]*(n+1);step=[None]*n
    prefix=[0]
    for value in raw:prefix.append(prefix[-1]+lengths[value])
    runs=[1]*n
    for i in range(n-2,-1,-1):
        if raw[i]==raw[i+1]:runs[i]=min(128,runs[i+1]+1)
    for i in range(n-1,-1,-1):
        best=None;choice=None
        for count in range(1,min(128,n-i)+1):
            nxt=i+count;used=count+1
            row=(lengths[count-1]+prefix[nxt]-prefix[i]+penalty*used+cost[nxt],used+symbols[nxt],1+packets[nxt],0,count)
            if best is None or row<best:best=row;choice=(False,count)
        for count in range(1,runs[i]+1):
            nxt=i+count
            row=(lengths[128+count-1]+lengths[raw[i]]+penalty*2+cost[nxt],2+symbols[nxt],1+packets[nxt],1,count)
            if row<best:best=row;choice=(True,count)
        cost[i],symbols[i],packets[i]=best[:3];step[i]=choice
    out=bytearray();at=0
    while at<n:
        repeated,count=step[at]
        if repeated:out.extend((128+count-1,raw[at]))
        else:out.append(count-1);out.extend(raw[at:at+count])
        at+=count
    assert decode_packets(out)==raw
    return out

def optimize_glyph(raw,original,codes):
    lengths=[codes[i][1] for i in range(256)]
    bits=lambda v:sum(lengths[x] for x in v)
    choices=[original]
    for penalty in [0,1,2,4,8,16,32]:
        v=packetize(raw,lengths,penalty)
        if len(v)<=len(original):
            choices.append(v)
            break
    best=min(choices,key=lambda v:((bits(v)+7)//8,bits(v),len(v),bytes(v)))
    assert decode_packets(best)==raw and len(best)<=len(original)
    return best


def optimize_streams(raws,originals,table,encode,rounds=5):
    """Choose the best measured global table; never exceed a glyph's budget."""
    codes,*_=table(originals)
    baseline=sum(len(encode(v,codes)) for v in originals)
    best=originals;best_size=baseline;observations=[]
    for iteration in range(rounds):
        current=[optimize_glyph(raw,old,codes) for raw,old in zip(raws,originals)]
        fresh,maximum,*_=table(current)
        size=sum(len(encode(v,fresh)) for v in current)
        observations.append(dict(iteration=iteration,payload_bytes=size,maximum_code_bits=maximum,
            packet_symbols=sum(map(len,current)),original_packet_symbols=sum(map(len,originals))))
        assert all(decode_packets(v)==raw and len(v)<=len(old) for raw,old,v in zip(raws,originals,current))
        if size<best_size:best,best_size=current,size
        if fresh==codes:break
        codes=fresh
    return best,dict(baseline_payload_bytes=baseline,selected_payload_bytes=best_size,
        recovered_payload_bytes=baseline-best_size,rounds=observations,
        per_glyph_symbol_budget_preserved=True)
