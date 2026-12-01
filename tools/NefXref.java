import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

public class NefXref extends GhidraScript {
    @Override
    public void run() throws Exception {
        long[] addrs = {
            0x103b7b20L, 0x103b7b24L, 0x103b7b28L, 0x103b7b3cL,
            0x103b79e8L, 0xc1d52d34L
        };
        for (long value : addrs) {
            Address address = toAddr(value);
            println("\n==== XREFS to " + address + " ====");
            for (Reference reference : getReferencesTo(address)) {
                Address from = reference.getFromAddress();
                Function caller = getFunctionContaining(from);
                println("  FROM " + from + " " + reference.getReferenceType() + " in " +
                    (caller == null ? "<no function>" : caller.getName() + "@" + caller.getEntryPoint()));
            }
        }
    }
}
