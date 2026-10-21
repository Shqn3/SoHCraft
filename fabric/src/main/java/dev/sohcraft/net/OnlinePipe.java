package dev.sohcraft.net;

import dev.sohcraft.SoHCraft;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.util.Arrays;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * One relayed TCP connection to a local ShipwrightOnline endpoint. Writes keep their order on a
 * single virtual thread; a reader forwards everything the socket sends to the sink.
 */
public final class OnlinePipe {
    public interface Sink {
        void data(byte[] bytes);
        void closed();
    }
    private final ExecutorService writer=Executors.newSingleThreadExecutor(Thread.ofVirtual().name("sohcraft-online-write").factory());
    private final AtomicBoolean closed=new AtomicBoolean();
    private final Sink sink;
    private volatile Socket socket;

    private OnlinePipe(Sink sink){this.sink=sink;}

    /** Host side: connect to the host's OOTServer on this PC. Writes sent before it connects wait for it. */
    public static OnlinePipe connect(int port,Sink sink){
        var pipe=new OnlinePipe(sink);
        pipe.writer.execute(()->{
            try{
                var s=new Socket();s.setTcpNoDelay(true);
                s.connect(new InetSocketAddress(InetAddress.getLoopbackAddress(),port),3000);
                pipe.socket=s;pipe.startReader();
            }catch(IOException e){SoHCraft.LOG.warn("SoHCraft: could not reach OOTServer on port {}: {}",port,e.getMessage());pipe.close();}
        });
        return pipe;
    }
    /** Guest side: a connection the local game opened to this client's relay port. */
    public static OnlinePipe accepted(Socket socket,Sink sink) throws IOException {
        socket.setTcpNoDelay(true);
        var pipe=new OnlinePipe(sink);pipe.socket=socket;pipe.startReader();
        return pipe;
    }
    public void write(byte[] data){
        if(closed.get())return;
        try{
            writer.execute(()->{
                try{var s=socket;if(s!=null&&!closed.get())s.getOutputStream().write(data);}
                catch(IOException e){close();}
            });
        }catch(java.util.concurrent.RejectedExecutionException ignored){}
    }
    /** Closes locally and tells the other side through the sink. */
    public void close(){close(true);}
    /** The other side already closed this stream: finish its queued writes, then close without echoing it back. */
    public void remoteClosed(){
        try{writer.execute(()->close(false));}
        catch(java.util.concurrent.RejectedExecutionException e){close(false);}
    }
    private void close(boolean notify){
        if(!closed.compareAndSet(false,true))return;
        writer.shutdown();
        var s=socket;if(s!=null)try{s.close();}catch(IOException ignored){}
        if(notify)sink.closed();
    }
    public boolean isClosed(){return closed.get();}
    private void startReader(){
        Thread.ofVirtual().name("sohcraft-online-read").start(()->{
            byte[] buffer=new byte[OnlineProtocol.MAX_CHUNK];
            try{
                InputStream in=socket.getInputStream();int n;
                while(!closed.get()&&(n=in.read(buffer))>0)sink.data(Arrays.copyOf(buffer,n));
            }catch(IOException ignored){}
            close();
        });
    }
}
