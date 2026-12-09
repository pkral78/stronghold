// Ghidra post-analysis script to export decompiled C for selected overlays (or all).
//
// Usage:
//   ExportDecomp.java <flat_map.json> <out_dir> [comma_separated_overlay_ids | all]
//
// @category Stronghold

import java.io.File;
import java.io.FileReader;
import java.io.FileWriter;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

import com.google.gson.Gson;
import com.google.gson.reflect.TypeToken;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.SegmentedAddress;
import ghidra.program.model.address.SegmentedAddressSpace;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;

public class ExportDecomp extends GhidraScript {

    @SuppressWarnings("unchecked")
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) {
            printerr("Usage: ExportDecomp.java <flat_map.json> <out_dir> [ids_or_all]");
            return;
        }
        File mapFile = new File(args[0]);
        File outDir = new File(args[1]);
        outDir.mkdirs();

        String filter = args.length >= 3 ? args[2] : "4,29,50";
        Set<Integer> wanted = null;
        if (!"all".equalsIgnoreCase(filter)) {
            wanted = new HashSet<>();
            for (String tok : filter.split(",")) {
                tok = tok.trim();
                if (!tok.isEmpty()) wanted.add(Integer.parseInt(tok));
            }
        }

        Gson gson = new Gson();
        Map<String, Object> flatMap;
        try (FileReader fr = new FileReader(mapFile)) {
            flatMap = gson.fromJson(fr, new TypeToken<Map<String, Object>>() {}.getType());
        }

        SegmentedAddressSpace segSpace = (SegmentedAddressSpace) currentProgram.getAddressFactory().getDefaultAddressSpace();
        int baseSeg = 0x1000;
        var entryIter = currentProgram.getSymbolTable().getExternalEntryPointIterator();
        if (entryIter.hasNext()) {
            Address ep = entryIter.next();
            if (ep instanceof SegmentedAddress) {
                baseSeg = ((SegmentedAddress) ep).getSegment();
            }
        }

        FunctionManager fm = currentProgram.getFunctionManager();
        println(String.format("Post-analysis summary: total functions discovered = %d", fm.getFunctionCount()));

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        List<Map<String, Object>> overlays = (List<Map<String, Object>>) flatMap.get("overlays");
        for (Map<String, Object> ovr : overlays) {
            int oid = ((Number) ovr.get("overlay_id")).intValue();
            if (wanted != null && !wanted.contains(oid)) continue;
            Object flatSegObj = ovr.get("flat_seg");
            int codeSize = ((Number) ovr.get("code_size")).intValue();
            if (flatSegObj == null || codeSize <= 0) continue;

            int absFlatSeg = baseSeg + ((Number) flatSegObj).intValue();
            Address start = segSpace.getAddress(absFlatSeg, 0);
            Address end = segSpace.getAddress(absFlatSeg, codeSize - 1);

            int fnCount = 0;
            File outFile = new File(outDir, String.format("ovr_%02d_decomp.c", oid));
            try (FileWriter fw = new FileWriter(outFile)) {
                fw.write(String.format("/* Ghidra decompilation of STRONG_FLAT.EXE OVR_%02d (seg 0x%04x, %d bytes) */\n\n",
                        oid, absFlatSeg, codeSize));
                for (Function fn : fm.getFunctions(start, true)) {
                    if (fn.getEntryPoint().compareTo(end) > 0) break;
                    fnCount++;
                    DecompileResults res = decomp.decompileFunction(fn, 30, monitor);
                    if (res != null && res.decompileCompleted() && res.getDecompiledFunction() != null) {
                        fw.write(String.format("// %s @ %s\n", fn.getName(), fn.getEntryPoint()));
                        fw.write(res.getDecompiledFunction().getC());
                        fw.write("\n");
                    }
                }
            }
            println(String.format("Exported OVR_%02d (%d functions) -> %s", oid, fnCount, outFile.getAbsolutePath()));
        }

        decomp.dispose();
    }
}
