#include "Rendering/TrueSyncDebugViewPass.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "GlobalShader.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphBuilder.h"
#include "Rendering/TrueSyncStencilZone.h"
#include "RHIStaticStates.h"
#include "SceneRenderTargetParameters.h"
#include "SceneView.h"

class FTrueSyncStencilZoneDebugPS final : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FTrueSyncStencilZoneDebugPS);
	SHADER_USE_PARAMETER_STRUCT(FTrueSyncStencilZoneDebugPS, FGlobalShader);

	/** 셰이더 쪽 배열 크기. TS_MAX_STENCIL_ZONES define으로 그대로 넘어간다. */
	static constexpr int32 MaxZones = 8;

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}

	static void ModifyCompilationEnvironment(
		const FGlobalShaderPermutationParameters& Parameters,
		FShaderCompilerEnvironment& OutEnvironment)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, OutEnvironment);
		OutEnvironment.SetDefine(TEXT("TS_MAX_STENCIL_ZONES"), MaxZones);
	}

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
		SHADER_PARAMETER_STRUCT_INCLUDE(FSceneTextureShaderParameters, SceneTextures)
		SHADER_PARAMETER_STRUCT(FScreenPassTextureViewportParameters, InputViewport)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, InputSceneColorTexture)
		SHADER_PARAMETER_SAMPLER(SamplerState, InputSceneColorSampler)
		SHADER_PARAMETER_ARRAY(FVector4f, ZoneColorAndValue, [MaxZones])
		SHADER_PARAMETER(uint32, NumZones)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
};

IMPLEMENT_GLOBAL_SHADER(
	FTrueSyncStencilZoneDebugPS,
	"/Plugin/TrueSyncShading/Private/TrueSyncDebugView.usf",
	"StencilZonesPS",
	SF_Pixel);

namespace
{
	struct FZoneDebugColor
	{
		ETrueSyncStencilZone Zone;
		FLinearColor Color;
	};

	/** None을 뺀 모든 존의 표시 색. 목록에 없는 스텐실 값은 셰이더가 자홍색으로 칠한다. */
	const FZoneDebugColor ZoneDebugColors[] =
	{
		{ ETrueSyncStencilZone::Character,     FLinearColor(0.95f, 0.25f, 0.20f) },
		{ ETrueSyncStencilZone::CharacterFace, FLinearColor(1.00f, 0.85f, 0.20f) },
		{ ETrueSyncStencilZone::CharacterHair, FLinearColor(0.20f, 0.80f, 1.00f) },
	};

	constexpr int32 NumZoneDebugColors = static_cast<int32>(UE_ARRAY_COUNT(ZoneDebugColors));

	static_assert(
		NumZoneDebugColors == static_cast<int32>(ETrueSyncStencilZone::Count) - 1,
		"ETrueSyncStencilZone에 값을 추가했으면 ZoneDebugColors에도 색을 추가한다.");
	static_assert(
		NumZoneDebugColors <= FTrueSyncStencilZoneDebugPS::MaxZones,
		"존이 셰이더 배열 크기를 넘었다. MaxZones를 늘린다.");
}

FScreenPassTexture TrueSyncShading::AddStencilZoneDebugPass(
	FRDGBuilder& GraphBuilder,
	const FSceneView& View,
	const FPostProcessMaterialInputs& Inputs)
{
	if (View.GetFeatureLevel() < ERHIFeatureLevel::SM5 || !Inputs.SceneTextures.SceneTextures)
	{
		return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
	}

	const FScreenPassTexture SceneColor = FScreenPassTexture::CopyFromSlice(
		GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
	if (!SceneColor.IsValid())
	{
		return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
	}

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
	TShaderMapRef<FScreenPassVS> VertexShader(ShaderMap);
	TShaderMapRef<FTrueSyncStencilZoneDebugPS> PixelShader(ShaderMap);
	if (!VertexShader.IsValid() || !PixelShader.IsValid())
	{
		return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
	}

	FScreenPassRenderTarget Output = Inputs.OverrideOutput;
	if (!Output.IsValid())
	{
		Output = FScreenPassRenderTarget::CreateFromInput(
			GraphBuilder, SceneColor, ERenderTargetLoadAction::ENoAction, TEXT("TrueSyncShading.DebugView"));
	}

	const FScreenPassTextureViewport InputViewport(SceneColor);
	const FScreenPassTextureViewport OutputViewport(Output);

	FTrueSyncStencilZoneDebugPS::FParameters* PassParameters =
		GraphBuilder.AllocParameters<FTrueSyncStencilZoneDebugPS::FParameters>();
	PassParameters->View = View.ViewUniformBuffer;
	PassParameters->SceneTextures = Inputs.SceneTextures;
	PassParameters->InputViewport = GetScreenPassTextureViewportParameters(InputViewport);
	PassParameters->InputSceneColorTexture = SceneColor.Texture;
	PassParameters->InputSceneColorSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();

	for (int32 Index = 0; Index < FTrueSyncStencilZoneDebugPS::MaxZones; ++Index)
	{
		PassParameters->ZoneColorAndValue[Index] = FVector4f(0.0f, 0.0f, 0.0f, 0.0f);
	}
	for (int32 Index = 0; Index < NumZoneDebugColors; ++Index)
	{
		const FZoneDebugColor& Entry = ZoneDebugColors[Index];
		PassParameters->ZoneColorAndValue[Index] = FVector4f(
			Entry.Color.R, Entry.Color.G, Entry.Color.B, static_cast<float>(Entry.Zone));
	}
	PassParameters->NumZones = static_cast<uint32>(NumZoneDebugColors);

	PassParameters->RenderTargets[0] = Output.GetRenderTargetBinding();

	AddDrawScreenPass(
		GraphBuilder,
		RDG_EVENT_NAME("TrueSyncShading.StencilZoneDebug"),
		View,
		OutputViewport,
		InputViewport,
		VertexShader,
		PixelShader,
		PassParameters);

	return MoveTemp(Output);
}
