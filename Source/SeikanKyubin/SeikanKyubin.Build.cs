// Copyright Epic Games, Inc. All Rights Reserved.

using System;
using System.Collections.Generic;
using System.IO;
using UnrealBuildTool;

public class SeikanKyubin : ModuleRules
{
	public SeikanKyubin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Lets module files include each other as "Flight/<File>.h".
		PublicIncludePaths.Add(ModuleDirectory);

		// FlightCore/FlightShip: the ship's public header includes FlightShipPawn.h, so the flight plugin's modules are
		// part of this module's public interface. FlightHUD: UFlightHudDataSource feeds the HUD. GameplayTags: the
		// delivery facts' type tags.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Niagara", "EngineCameras","FlightCore", "FlightShip", "FlightHUD", "ViewFlow", "GameplayTags", "ModelViewViewModel", "FieldNotification" });

		// Chaos: async physics tick body handle. PhysicsCore: runtime physical material.
		// Slate/SlateCore: the pause menu's C++-built widget tree.
		// DeveloperSettings: the FlightInputSettings spec's EnhancedInputDeveloperSettings.h include.
		// HTTP/Json/JsonUtilities: the record server client's requests and responses (Record/).
		PrivateDependencyModuleNames.AddRange(new string[] { "Chaos", "PhysicsCore", "Slate", "SlateCore", "DeveloperSettings", "RHI", "ProceduralMeshComponent", "InGameUI", "HTTP", "Json", "JsonUtilities" });

		// UnrealEd: the ship's PIE automation tests (SKKBShipModulePIE and SKKBShipPauseMenuPIE) end their play session
		// (FEndPlayMapCommand, Tests/AutomationEditorCommon.h), and skkb.Tune records an editor undo step
		// (FScopedTransaction); editor builds only. AssetRegistry: UStellarSystemSubsystem listens for asset removal.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "AssetRegistry" });
		}

		// The game target must ship with Config/Secrets.ini (the ranking server's Cloudflare Access token). The check
		// lives here rather than in SeikanKyubin.Target.cs because the editor's QueryTargets constructs the target rules
		// at startup, and throwing there would drop the game target from TargetInfo. Editor targets are never checked.
		if (Target.Type == TargetType.Game && !Target.bGenerateProjectFiles && Target.ProjectFile != null)
		{
			string SecretsFile = Path.Combine(Target.ProjectFile.Directory.FullName, "Config", "Secrets.ini");
			// Add the file even when it is missing: a missing external dependency also invalidates the makefile.
			ExternalDependencies.Add(SecretsFile);
			string Problem = FindRecordServerSecretsProblem(SecretsFile);
			if (Problem != null)
			{
				throw new BuildException("Config/Secrets.ini: " + Problem + ". Copy Config/Secrets.ini.example to Config/Secrets.ini and fill it from 1Password (game-dev for test builds; game-venue only for the venue build).");
			}
		}

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}

	/**
	 * The first problem in Secrets.ini, or null when it is complete. Mirrors SKKBRecordSecrets::Parse: the game target
	 * check and the runtime parser accept exactly the same files. Both remove at most one leading U+FEFF, accept CRLF,
	 * LF and a lone CR as line breaks, and trim only space (U+0020) and tab (U+0009) around a key or a value. Keep the
	 * two in sync.
	 */
	private static string FindRecordServerSecretsProblem(string SecretsPath)
	{
		if (!File.Exists(SecretsPath))
		{
			return "file not found";
		}

		string Text;
		try
		{
			Text = File.ReadAllText(SecretsPath);
		}
		catch (IOException)
		{
			return "file not found";
		}
		catch (UnauthorizedAccessException)
		{
			return "file not found";
		}
		if (Text.Length > 0 && Text[0] == '\uFEFF')
		{
			Text = Text.Substring(1);
		}

		bool bInSection = false;
		bool bSawSection = false;
		Dictionary<string, string> Values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
		string[] Lines = Text.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');
		foreach (string RawLine in Lines)
		{
			string Line = TrimRecordServerStart(RawLine);
			if (Line.Length == 0)
			{
				continue;
			}
			if (Line[0] == ';' || Line[0] == '#')
			{
				continue;
			}
			if (Line.StartsWith("[", StringComparison.Ordinal) && Line.EndsWith("]", StringComparison.Ordinal))
			{
				string SectionName = Line.Substring(1, Line.Length - 2);
				bInSection = string.Equals(SectionName, "RecordServer", StringComparison.OrdinalIgnoreCase);
				bSawSection |= bInSection;
				continue;
			}
			if (!bInSection)
			{
				continue;
			}
			int EqualsAt = Line.IndexOf('=');
			if (EqualsAt < 0)
			{
				continue;
			}
			string Key = TrimRecordServerEnd(TrimRecordServerStart(Line.Substring(0, EqualsAt)));
			string Value = TrimRecordServerEnd(TrimRecordServerStart(Line.Substring(EqualsAt + 1)));
			if (Value.Length >= 2 && Value[0] == '"' && Value[Value.Length - 1] == '"')
			{
				Value = Value.Substring(1, Value.Length - 2);
			}
			Values[Key] = Value;
		}

		if (!bSawSection)
		{
			return "no [RecordServer] section";
		}
		string Environment;
		if (!Values.TryGetValue("Environment", out Environment) ||
			(!string.Equals(Environment, "dev", StringComparison.OrdinalIgnoreCase) &&
			 !string.Equals(Environment, "prod", StringComparison.OrdinalIgnoreCase)))
		{
			return "Environment must be dev or prod";
		}
		string ClientId;
		if (!Values.TryGetValue("ClientId", out ClientId) || ClientId.Length == 0)
		{
			return "ClientId is empty";
		}
		string ClientSecret;
		if (!Values.TryGetValue("ClientSecret", out ClientSecret) || ClientSecret.Length == 0)
		{
			return "ClientSecret is empty";
		}
		return null;
	}

	/** True for the only two characters the secrets parsers treat as whitespace. */
	private static bool IsRecordServerSpaceOrTab(char Char)
	{
		return Char == ' ' || Char == '\t';
	}

	private static string TrimRecordServerStart(string Value)
	{
		int Start = 0;
		while (Start < Value.Length && IsRecordServerSpaceOrTab(Value[Start]))
		{
			++Start;
		}
		return (Start == 0) ? Value : Value.Substring(Start);
	}

	private static string TrimRecordServerEnd(string Value)
	{
		int End = Value.Length;
		while (End > 0 && IsRecordServerSpaceOrTab(Value[End - 1]))
		{
			--End;
		}
		return (End == Value.Length) ? Value : Value.Substring(0, End);
	}
}
