import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;

public class RawPathResearch extends GhidraScript {
    @Override
    public void run() throws Exception {
        println("PROGRAM " + currentProgram.getName());
        println("LANGUAGE " + currentProgram.getLanguageID());
        println("IMAGE_BASE " + currentProgram.getImageBase());
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            println("BLOCK " + block.getName() + " " + block.getStart() + "-" + block.getEnd());
        }
        long[] defaults = {
            0x1078aad6L, 0x1078b3f6L, 0x1078b416L, 0x1078b616L,
            0x1244d188L, 0x1244df18L, 0x1244df34L, 0x1244dfc0L,
            0x1244dfdcL, 0x1244e9ecL, 0x103a2958L, 0x103a28f0L,
            0x103a2922L, 0x10104510L
        };
        String[] args = getScriptArgs();
        if (args.length > 0) {
            defaults = new long[args.length];
            for (int i = 0; i < args.length; i++) {
                defaults[i] = Long.decode(args[i]);
            }
        }
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        for (long value : defaults) {
            Address address = toAddr(value);
            println("\nTARGET " + address);
            Instruction instruction = getInstructionAt(address);
            if (instruction != null) {
                println("INSTRUCTION " + instruction);
            }
            Data data = getDataContaining(address);
            if (data != null) {
                println("DATA " + data.getAddress() + " " + data.getDataType() + " " + data.getValue());
            }
            Function function = getFunctionContaining(address);
            if (function != null) {
                println("FUNCTION " + function.getName() + " " + function.getEntryPoint() + " " + function.getBody());
                DecompileResults result = decompiler.decompileFunction(function, 60, monitor);
                if (result.decompileCompleted()) {
                    println("DECOMPILE\n" + result.getDecompiledFunction().getC());
                } else {
                    println("DECOMPILE_ERROR " + result.getErrorMessage());
                }
            }
            for (Reference reference : getReferencesTo(address)) {
                Address from = reference.getFromAddress();
                Function caller = getFunctionContaining(from);
                println("REF " + from + " " + reference.getReferenceType() + " " +
                    (caller == null ? "<no function>" : caller.getName() + "@" + caller.getEntryPoint()));
            }
        }
    }
}
