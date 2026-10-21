package dev.sohcraft.net;
/** Accept a server address or a pasted e4mc URL before leaving the current world. */
public final class JoinAddress {
    public static String normalize(String input) {
        String value=input.trim().replaceFirst("(?i)^https?://","").replaceFirst("/+$","");
        if(value.length()>253 || value.isEmpty() || value.chars().anyMatch(Character::isWhitespace)
            || value.contains("/") || value.contains("?") || value.contains("#") || value.contains("@"))
            throw new IllegalArgumentException("Paste the e4mc domain or server address, without a path.");
        String host=value,port=null;
        if(value.startsWith("[")){
            int end=value.indexOf(']');
            if(end<2)throw new IllegalArgumentException("Invalid IPv6 server address.");
            host=value.substring(1,end);
            if(!host.matches("[0-9a-fA-F:]+"))throw new IllegalArgumentException("Invalid IPv6 server address.");
            if(end+1<value.length()){
                if(value.charAt(end+1)!=':')throw new IllegalArgumentException("Invalid port.");
                port=value.substring(end+2);
            }
        }else{
            int colon=value.indexOf(':');
            if(colon>=0){host=value.substring(0,colon);port=value.substring(colon+1);}
            if(!host.matches("[a-zA-Z0-9](?:[a-zA-Z0-9.-]*[a-zA-Z0-9])?") || host.contains(".."))
                throw new IllegalArgumentException("Invalid server address.");
        }
        if(port!=null){
            try{int n=Integer.parseInt(port);if(n<1||n>65535)throw new NumberFormatException();}
            catch(NumberFormatException e){throw new IllegalArgumentException("Port must be between 1 and 65535.");}
        }
        return value;
    }
}
