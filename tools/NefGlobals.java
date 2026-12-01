import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class NefGlobals extends GhidraScript {
    @Override
    public void run() throws Exception {
        long[] addrs = {
            0x103b7b20L, 0x103b7b24L, 0x103b7b28L, 0x103b7b2cL,
            0x103b7b30L, 0x103b7b34L, 0x103b7b38L,
            0xc180963cL, 0xc1809640L
        };
        for (long value : addrs) {
            Address address = toAddr(value);
            try {
                long word = currentProgram.getMemory().getInt(address) & 0xffffffffL;
                println(String.format("WORD 0x%08x = 0x%08x", value, word));
            } catch (Exception e) {
                println(String.format("WORD 0x%08x = <%s>", value, e.getMessage()));
            }
        }
    }
}
