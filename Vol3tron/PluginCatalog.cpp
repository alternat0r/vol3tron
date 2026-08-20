#include "pch.h"
#include "PluginCatalog.h"

namespace PluginCatalog
{
	static const LPCTSTR kPlugins[] = {
		// Windows
		_T("windows.info.Info"),
		_T("windows.pslist.PsList"),
		_T("windows.pstree.PsTree"),
		_T("windows.psscan.PsScan"),
		_T("windows.cmdline.CmdLine"),
		_T("windows.dlllist.DllList"),
		_T("windows.handles.Handles"),
		_T("windows.getsids.GetSIDs"),
		_T("windows.envars.Envars"),
		_T("windows.netscan.NetScan"),
		_T("windows.netstat.NetStat"),
		_T("windows.malfind.Malfind"),
		_T("windows.hollowprocesses.HollowProcesses"),
		_T("windows.ldrmodules.LdrModules"),
		_T("windows.modules.Modules"),
		_T("windows.modscan.ModScan"),
		_T("windows.driverscan.DriverScan"),
		_T("windows.svcscan.SvcScan"),
		_T("windows.filescan.FileScan"),
		_T("windows.dumpfiles.DumpFiles"),
		_T("windows.registry.hivelist.HiveList"),
		_T("windows.registry.printkey.PrintKey"),
		_T("windows.registry.userassist.UserAssist"),
		_T("windows.registry.certificates.Certificates"),
		_T("windows.hashdump.Hashdump"),
		_T("windows.cachedump.Cachedump"),
		_T("windows.lsadump.Lsadump"),
		_T("windows.mbrscan.MBRScan"),
		_T("windows.mftscan.MFTScan"),
		_T("windows.strings.Strings"),
		_T("windows.vadinfo.VadInfo"),
		_T("windows.vadyarascan.VadYaraScan"),
		_T("windows.yarascan.YaraScan"),
		_T("windows.callbacks.Callbacks"),
		_T("windows.ssdt.SSDT"),
		_T("windows.timers.Timers"),
		_T("windows.mutantscan.MutantScan"),
		_T("windows.symlinkscan.SymlinkScan"),
		_T("windows.privileges.Privs"),
		_T("windows.sessions.Sessions"),
		_T("windows.skeleton_key_check.Skeleton_Key_Check"),
		_T("windows.bigpools.BigPools"),
		_T("windows.poolscanner.PoolScanner"),
		_T("windows.crashinfo.Crashinfo"),
		_T("windows.debugregisters.DebugRegisters"),
		_T("windows.devicetree.DeviceTree"),
		_T("windows.iat.IAT"),
		_T("windows.joblinks.JobLinks"),
		_T("windows.memmap.Memmap"),
		_T("windows.pedump.PEDump"),
		_T("windows.pstenants.PsTenants"),
		_T("windows.registry.scheduled_tasks.ScheduledTasks"),
		_T("windows.registry.getcellroutine.GetCellRoutine"),
		_T("windows.statistics.Statistics"),
		_T("windows.suspicious_threads.SuspiciousThreads"),
		_T("windows.threads.Threads"),
		_T("windows.unloadedmodules.UnloadedModules"),
		_T("windows.unhooked_system_calls.unhooked_system_calls"),
		_T("windows.verinfo.VerInfo"),
		_T("windows.virtmap.VirtMap"),

		// Linux
		_T("linux.bash.Bash"),
		_T("linux.pslist.PsList"),
		_T("linux.pstree.PsTree"),
		_T("linux.psscan.PsScan"),
		_T("linux.pscallstack.PsCallStack"),
		_T("linux.proc.Maps"),
		_T("linux.lsmod.Lsmod"),
		_T("linux.lsof.Lsof"),
		_T("linux.netstat.Netstat"),
		_T("linux.malfind.Malfind"),
		_T("linux.check_afinfo.Check_afinfo"),
		_T("linux.check_creds.Check_creds"),
		_T("linux.check_idt.Check_idt"),
		_T("linux.check_modules.Check_modules"),
		_T("linux.check_syscall.Check_syscall"),
		_T("linux.elfs.Elfs"),
		_T("linux.envars.Envars"),
		_T("linux.hidden_modules.Hidden_modules"),
		_T("linux.iomem.IOMem"),
		_T("linux.kmsg.Kmsg"),
		_T("linux.library_list.LibraryList"),
		_T("linux.mountinfo.MountInfo"),
		_T("linux.sockstat.Sockstat"),
		_T("linux.tty_check.tty_check"),
		_T("linux.vmaregexscan.VmaRegExScan"),
		_T("linux.vmayarascan.VmaYaraScan"),

		// Mac
		_T("mac.bash.Bash"),
		_T("mac.pslist.PsList"),
		_T("mac.pstree.PsTree"),
		_T("mac.psaux.Psaux"),
		_T("mac.lsmod.Lsmod"),
		_T("mac.lsof.Lsof"),
		_T("mac.netstat.Netstat"),
		_T("mac.malfind.Malfind"),
		_T("mac.check_syscall.Check_syscall"),
		_T("mac.check_sysctl.Check_sysctl"),
		_T("mac.check_trap_table.Check_trap_table"),
		_T("mac.ifconfig.Ifconfig"),
		_T("mac.kauth_listeners.Kauth_listeners"),
		_T("mac.kauth_scopes.Kauth_scopes"),
		_T("mac.mount.Mount"),
		_T("mac.netstat.Netstat"),
		_T("mac.socket_filters.Socket_filters"),
		_T("mac.timers.Timers"),
		_T("mac.trustedbsd.Trustedbsd"),
		_T("mac.vfsevents.VFSevents"),

		// Generic / cross-platform
		_T("banners.Banners"),
		_T("configwriter.ConfigWriter"),
		_T("frameworkinfo.FrameworkInfo"),
		_T("isfinfo.IsfInfo"),
		_T("layerwriter.LayerWriter"),
		_T("regexscan.RegExScan"),
		_T("timeliner.Timeliner"),
		_T("vmscan.Vmscan"),
		_T("yarascan.YaraScan"),
	};

	const std::vector<CString>& GetPlugins()
	{
		static std::vector<CString> plugins(std::begin(kPlugins), std::end(kPlugins));
		return plugins;
	}

	std::vector<CString> GetPluginsForOS(TargetOS os)
	{
		if (os == TargetOS::All)
			return GetPlugins();

		std::vector<CString> result;
		for (const CString& p : GetPlugins())
		{
			bool isWindows = p.Left(8) == _T("windows.");
			bool isLinux = p.Left(6) == _T("linux.");
			bool isMac = p.Left(4) == _T("mac.");
			bool isGeneric = !isWindows && !isLinux && !isMac;

			if (isGeneric ||
				(os == TargetOS::Windows && isWindows) ||
				(os == TargetOS::Linux && isLinux) ||
				(os == TargetOS::Mac && isMac))
			{
				result.push_back(p);
			}
		}
		return result;
	}
}
