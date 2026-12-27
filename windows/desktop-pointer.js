const desktopPointer = window.chrome?.webview;
desktopPointer?.addEventListener('message',event=>{
 if(event.data==='locked'){
  native=true;
  if(aiming){look=null;setPointer('locked');}
  else desktopPointer.postMessage('release');
 }else if(event.data==='released'){
  native=aiming=false;edge=look=null;setPointer('released');
 }else if(native&&aiming&&!rag&&typeof event.data==='string'&&event.data.startsWith('move ')){
  const [,x,y]=event.data.split(' ');
  cameraDelta(Number(x),Number(y));
 }
});
