#pragma once
#include "ProceduralMeshComponent.h"

namespace FinalFX
{
	/**
 * 각성 파이널 연출의 프로시저럴 메시 버퍼
 * 사각형을 쌓아 섹션 하나로 올리고, 사각형마다 (생성 시각, 역할 번호)를 UV1(Meta)로 셰이더에 넘김
 */
	struct FMesh
	{
		TArray<FVector> V;
		TArray<FVector2D> UV, Meta;
		TArray<int32> I;

		void Quad(FVector A, FVector B, FVector C, FVector D, float Born, float Role, float U0 = 0, float U1 = 1)
		{
			int32 N = V.Num();
			V.Append({A, B, C, D});
			UV.Append({{U0, 0}, {U1, 0}, {U1, 1}, {U0, 1}});
			for (int K = 0; K < 4; ++K)
			{
				Meta.Add({Born, Role});
			}
			I.Append({N, N + 1, N + 2, N, N + 2, N + 3});
		}

		void Build(UProceduralMeshComponent* M)
		{
			M->CreateMeshSection_LinearColor(0, V, I, {}, UV, Meta, {}, {}, {}, {}, false);
		}
	};
}
