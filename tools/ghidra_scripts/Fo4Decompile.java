// Prints the decompiled C of each function containing one of the given addresses, and the program's
// function count. Run through tools/ghidra_decompile.sh.
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class Fo4Decompile extends GhidraScript {
	@Override
	protected void run() throws Exception {
		println("functions: " + currentProgram.getFunctionManager().getFunctionCount());
		DecompInterface decompiler = new DecompInterface();
		decompiler.openProgram(currentProgram);
		for (String text : getScriptArgs()) {
			Address address = toAddr(text);
			Function function = getFunctionContaining(address);
			if (function == null) {
				println("no function at " + text);
				continue;
			}
			DecompileResults results = decompiler.decompileFunction(function, 120, monitor);
			println("=== " + text + " in " + function.getName() + " at " + function.getEntryPoint());
			println(results.decompileCompleted() ? results.getDecompiledFunction().getC() : results.getErrorMessage());
		}
		decompiler.dispose();
	}
}
