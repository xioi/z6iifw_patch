import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Reference;

public class NefSubmitResearch extends GhidraScript {
    private DecompInterface decompiler;

    private void dump(long value) throws Exception {
        Address address = toAddr(value);
        Function function = getFunctionContaining(address);
        if (function == null) {
            disassemble(address);
            function = createFunction(address, null);
        }
        println("\n==== TARGET " + address + " ====");
        if (function != null) {
            println("FUNCTION " + function.getName() + " " + function.getEntryPoint() + " " + function.getBody());
            DecompileResults result = decompiler.decompileFunction(function, 90, monitor);
            if (result.decompileCompleted()) {
                println(result.getDecompiledFunction().getC());
            } else {
                println("DECOMPILE_ERROR " + result.getErrorMessage());
            }
        } else {
            println("NO FUNCTION at " + address);
        }
    }

    private void callers(long value) throws Exception {
        Address target = toAddr(value);
        println("\n==== BL CALLERS of " + target + " ====");
        Memory memory = currentProgram.getMemory();
        for (MemoryBlock block : memory.getBlocks()) {
            if (!block.isInitialized()) continue;
            Address start = block.getStart();
            Address end = block.getEnd();
            Address cursor = start;
            while (cursor != null && cursor.compareTo(end) < 0) {
                Instruction instruction = getInstructionAt(cursor);
                if (instruction != null) {
                    String mnemonic = instruction.getMnemonicString();
                    if (mnemonic.startsWith("BL")) {
                        for (Reference reference : instruction.getReferencesFrom()) {
                            if (reference.getToAddress().equals(target)) {
                                Function caller = getFunctionContaining(instruction.getAddress());
                                println("CALLER " + instruction.getAddress() + " " + mnemonic + " in " +
                                    (caller == null ? "<none>" : caller.getName() + "@" + caller.getEntryPoint()));
                            }
                        }
                    }
                    cursor = instruction.getMaxAddress().add(1);
                } else {
                    cursor = cursor.add(2);
                }
            }
        }
    }

    @Override
    public void run() throws Exception {
        decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        String[] args = getScriptArgs();
        for (String arg : args) {
            if (arg.startsWith("callers:")) {
                callers(Long.decode(arg.substring("callers:".length())));
            } else {
                dump(Long.decode(arg));
            }
        }
    }
}
