// Ghidra pre-analysis script for flattened Stronghold (1993, SSI) STRONG_FLAT.EXE.
// 1. Sets DS = DGROUP (Borland C++ 3.0/3.1 Large Model) on all code segments.
// 2. Applies all matched Borland CRT & OVERLAY.LIB symbols from docs/crt_symbols.json.
// 3. Creates functions + linked thunks for all 756 INT 3Fh overlay entry points.
//
// @category Stronghold

import java.io.File;
import java.io.FileReader;
import java.math.BigInteger;
import java.util.List;
import java.util.Map;

import com.google.gson.Gson;
import com.google.gson.reflect.TypeToken;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.address.SegmentedAddress;
import ghidra.program.model.address.SegmentedAddressSpace;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.ProgramContext;
import ghidra.program.model.symbol.Namespace;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.SymbolTable;

public class SetupStronghold extends GhidraScript {

    @SuppressWarnings("unchecked")
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            printerr("Usage: SetupStronghold.java <path/to/flat_map.json> [path/to/crt_symbols.json]");
            return;
        }
        File mapFile = new File(args[0]);
        File crtFile = args.length >= 2 ? new File(args[1]) : null;

        Gson gson = new Gson();
        Map<String, Object> flatMap;
        try (FileReader fr = new FileReader(mapFile)) {
            flatMap = gson.fromJson(fr, new TypeToken<Map<String, Object>>() {}.getType());
        }

        AddressSpace space = currentProgram.getAddressFactory().getDefaultAddressSpace();
        if (!(space instanceof SegmentedAddressSpace)) {
            printerr("Expected SegmentedAddressSpace for 16-bit real-mode x86, got: " + space.getClass().getName());
            return;
        }
        SegmentedAddressSpace segSpace = (SegmentedAddressSpace) space;

        // Determine base load segment from program entry point (original CS:IP = 0000:0000)
        int baseSeg = 0x1000;
        var entryIter = currentProgram.getSymbolTable().getExternalEntryPointIterator();
        if (entryIter.hasNext()) {
            Address ep = entryIter.next();
            if (ep instanceof SegmentedAddress) {
                baseSeg = ((SegmentedAddress) ep).getSegment();
            }
        }
        int dgroupSeg = baseSeg + 0x1410;
        println(String.format("Detected MZ baseSeg=0x%04x, DGROUP=0x%04x", baseSeg, dgroupSeg));

        Register dsReg = currentProgram.getRegister("DS");
        ProgramContext ctx = currentProgram.getProgramContext();
        FunctionManager fm = currentProgram.getFunctionManager();
        SymbolTable st = currentProgram.getSymbolTable();

        // Set DS = DGROUP on resident code segments
        List<Map<String, Object>> resSegs = (List<Map<String, Object>>) flatMap.get("resident_code_segments");
        for (Map<String, Object> rs : resSegs) {
            int seg = ((Number) rs.get("seg")).intValue();
            int size = ((Number) rs.get("size")).intValue();
            if (size <= 0) continue;
            Address start = segSpace.getAddress(baseSeg + seg, 0);
            Address end = segSpace.getAddress(baseSeg + seg, size - 1);
            try {
                ctx.setValue(dsReg, start, end, BigInteger.valueOf(dgroupSeg));
            } catch (Exception e) {
                println("Warning: could not set DS on resident seg " + Integer.toHexString(seg) + ": " + e.getMessage());
            }
        }

        // Apply Borland CRT & OVERLAY.LIB symbols if provided
        int labeledCrt = 0;
        if (crtFile != null && crtFile.exists()) {
            List<Map<String, Object>> crtSyms;
            try (FileReader fr = new FileReader(crtFile)) {
                crtSyms = gson.fromJson(fr, new TypeToken<List<Map<String, Object>>>() {}.getType());
            }
            Namespace crtNs = st.getNamespace("CRT", currentProgram.getGlobalNamespace());
            if (crtNs == null) {
                crtNs = st.createNameSpace(currentProgram.getGlobalNamespace(), "CRT", SourceType.USER_DEFINED);
            }
            for (Map<String, Object> sym : crtSyms) {
                int relSeg = ((Number) sym.get("rel_seg")).intValue();
                int offset = ((Number) sym.get("offset")).intValue();
                String rawName = (String) sym.get("name");
                // Strip leading underscore for cleaner C names, keep @ helpers intact
                String name = rawName.startsWith("_") && !rawName.startsWith("__")
                        ? rawName.substring(1) : rawName;
                Address addr = segSpace.getAddress(baseSeg + relSeg, offset);

                // Skip known data labels in code segments (___first, ___last, ___rover, __OVRGROUP, __DGROUP)
                if (rawName.startsWith("___") || rawName.equals("__OVRGROUP") || rawName.equals("__DGROUP")) {
                    createLabel(addr, rawName, true, SourceType.USER_DEFINED);
                    continue;
                }
                disassemble(addr);
                Function fn = fm.getFunctionAt(addr);
                if (fn == null) {
                    fn = createFunction(addr, name);
                }
                if (fn != null) {
                    try {
                        fn.setName(name, SourceType.USER_DEFINED);
                        fn.setParentNamespace(crtNs);
                        labeledCrt++;
                    } catch (Exception ignored) {
                    }
                } else {
                    createLabel(addr, name, true, SourceType.USER_DEFINED);
                }
            }
            println(String.format("Labeled %d Borland CRT/OVERLAY functions from %s", labeledCrt, crtFile.getName()));
        }

        // Process all 51 overlays
        List<Map<String, Object>> overlays = (List<Map<String, Object>>) flatMap.get("overlays");
        int createdFuncs = 0;
        int createdThunks = 0;

        for (Map<String, Object> ovr : overlays) {
            int oid = ((Number) ovr.get("overlay_id")).intValue();
            Object flatSegObj = ovr.get("flat_seg");
            int codeSize = ((Number) ovr.get("code_size")).intValue();
            if (flatSegObj == null || codeSize <= 0) continue;

            int flatSeg = ((Number) flatSegObj).intValue();
            int stubSeg = ((Number) ovr.get("stub_seg")).intValue();
            int absFlatSeg = baseSeg + flatSeg;
            int absStubSeg = baseSeg + stubSeg;

            Address ovrStart = segSpace.getAddress(absFlatSeg, 0);
            Address ovrEnd = segSpace.getAddress(absFlatSeg, codeSize - 1);
            try {
                ctx.setValue(dsReg, ovrStart, ovrEnd, BigInteger.valueOf(dgroupSeg));
            } catch (Exception e) {
                println("Warning: could not set DS on ovr_" + oid + ": " + e.getMessage());
            }

            String nsName = String.format("OVR_%02d", oid);
            Namespace ns = st.getNamespace(nsName, currentProgram.getGlobalNamespace());
            if (ns == null) {
                ns = st.createNameSpace(currentProgram.getGlobalNamespace(), nsName, SourceType.USER_DEFINED);
            }

            List<Map<String, Object>> thunks = (List<Map<String, Object>>) ovr.get("thunks");
            for (Map<String, Object> t : thunks) {
                int tIdx = ((Number) t.get("index")).intValue();
                int stubOff = ((Number) t.get("stub_off")).intValue();
                int targetOff = ((Number) t.get("target_off")).intValue();

                Address targetAddr = segSpace.getAddress(absFlatSeg, targetOff);
                Address stubAddr = segSpace.getAddress(absStubSeg, stubOff);

                disassemble(targetAddr);
                disassemble(stubAddr);

                String fnName = String.format("ovr%02d_fn_%04x", oid, targetOff);
                Function targetFn = fm.getFunctionAt(targetAddr);
                if (targetFn == null) {
                    targetFn = createFunction(targetAddr, fnName);
                    if (targetFn != null) {
                        createdFuncs++;
                    }
                }
                if (targetFn != null) {
                    try {
                        targetFn.setName(fnName, SourceType.USER_DEFINED);
                        targetFn.setParentNamespace(ns);
                    } catch (Exception ignored) {
                    }
                }

                String thunkName = String.format("thunk_ovr%02d_%02d_%04x", oid, tIdx, targetOff);
                Function stubFn = fm.getFunctionAt(stubAddr);
                if (stubFn == null) {
                    stubFn = createFunction(stubAddr, thunkName);
                }
                if (stubFn != null && targetFn != null) {
                    try {
                        stubFn.setThunkedFunction(targetFn);
                        stubFn.setName(thunkName, SourceType.USER_DEFINED);
                        createdThunks++;
                    } catch (Exception ignored) {
                    }
                }
            }
        }

        println(String.format("SetupStronghold pre-analysis complete: crt=%d, createdFuncs=%d, linkedThunks=%d, totalFunctions=%d",
                labeledCrt, createdFuncs, createdThunks, fm.getFunctionCount()));
    }
}
