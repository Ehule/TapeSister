// Receive a copy of the city mix. No microphone or system sound input.
class StreetRecorder extends AudioWorkletProcessor {
 constructor(){
    super();this.next();
    this.port.onmessage=()=>{this.flush();this.done=true;this.port.postMessage(null)};
 }
 next(){this.n=0;this.l=new Float32Array(4096);this.r=new Float32Array(4096)}
 flush(){
    if(this.n)this.port.postMessage([this.n,this.l,this.r],[this.l.buffer,this.r.buffer]);
    this.next();
 }
 process(inputs){
    if(this.done)return false;
    const [l,r]=inputs[0];
    if(l)for(let i=0;i<l.length;i++){
       this.l[this.n]=l[i];this.r[this.n++]=(r||l)[i];
       if(this.n===4096)this.flush();
    }
    return true;
 }
}
registerProcessor('sestra-street',StreetRecorder);
