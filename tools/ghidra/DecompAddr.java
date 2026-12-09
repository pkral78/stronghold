// Disassemble, create function, and decompile a single seg:off address in STRONG_FLAT.EXE.
// Usage: DecompAddr.java <rel_seg_hex> <off_hex> <func_name> <out_c_file>
// @category Stronghold

import java.io.File;
import java.io.FileWriter;
import java.math.BigInteger;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.SegmentedAddress;
import ghidra.program.model.address.SegmentedAddressSpace;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.SourceType;

public class DecompAddr extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        int relSeg = Integer.parseInt(args[0], 16);
        int off = Integer.parseInt(args[1], 16);
        String name = args[2];
        File outFile = new File(args[3]);

        SegmentedAddressSpace segSpace = (SegmentedAddressSpace) currentProgram.getAddressFactory().getDefaultAddressSpace();
        int baseSeg = 0x1000;
        var epIter = currentProgram.getSymbolTable().getExternalEntryPointIterator();
        if (epIter.hasNext()) {
            Address ep = epIter.next();
            if (ep instanceof SegmentedAddress) {
                baseSeg = ((SegmentedAddress) ep).getSegment();
            }
        }
        int dgroupSeg = baseSeg + 0x1410;
        Address addr = segSpace.getAddress(baseSeg + relSeg, off);
        Register dsReg = currentProgram.getRegister("DS");
        try {
            currentProgram.getProgramContext().setValue(dsReg, addr, addr.add(0x900), BigInteger.valueOf(dgroupSeg));
        } catch (Exception ignored) {}

        disassemble(addr);
        Function fn = getFunctionAt(addr);
        if (fn == null) {
            fn = createFunction(addr, name);
        } else {
            fn.setName(name, SourceType.USER_DEFINED);
        }

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);
        DecompileResults res = decomp.decompileFunction(fn, 60, monitor);
        outFile.getParentFile().mkdirs();
        try (FileWriter fw = new FileWriter(outFile)) {
            fw.write(String.format("/* Decompiled %s @ %s */\n\n", name, addr));
            if (res != null && res.decompileCompleted() && res.getDecompiledFunction() != null) {
                fw.write(res.getDecompiledFunction().getC());
            } else {
                fw.write("/* Decompilation failed */\n");
            }
        }
        decomp.dispose();
        println("Wrote " + outFile.getAbsolutePath());
    }
}
