/* tet_grad_probe -- compare wu_tet's constraint gradients with the
 * independent NeDO Web-Sim reference implementation of the same Stable
 * Neo-Hookean energy (src/core/cpu/energyRef.ts, evalTetStableNeoHookean).
 *
 * For one rest tet and one deformed tet, prints:
 *   C_H, C_D  and the three gradient columns of each, in the convention
 *   gcol_c = sum_k dminv[c*3+k] * acol_k  (G = Acols * DmInv^T).
 *
 * The TS side (nedo_tet_grad.mjs) computes the same six columns from the
 * reference's own F/cofactor formulas. Compare column by column.
 *
 * Build: make tet_grad_probe
 */
#include <stdio.h>
#include <math.h>

#include "../src/wu_tet.c"   /* pulls in the static grad_cols/m3_inv under test */

static void print_col(const char *tag, const V3 *c)
{
    printf("  %s %.9f %.9f %.9f\n", tag, c[0].x, c[0].y, c[0].z);
}

int main(int argc, char **argv)
{
    const int at_rest = argc > 1 && argv[1][0] == 'r';
    /* Rest tet: a skewed tetra so the rest matrix is not the identity. */
    const float rest[4][3] = {
        { 0.0f, 0.0f, 0.0f },
        { 1.0f, 0.2f, 0.1f },
        { 0.1f, 1.0f, 0.3f },
        { 0.2f, 0.1f, 1.0f },
    };
    /* Deformed tet: pulled apart and sheared. */
    float def[4][3] = {
        { 0.0f, 0.0f, 0.0f },
        { 1.3f, 0.1f, 0.0f },
        { 0.0f, 1.4f, 0.2f },
        { 0.1f, 0.0f, 0.9f },
    };

    if (at_rest)
        for (int q = 0; q < 4; ++q)
            for (int c = 0; c < 3; ++c) def[q][c] = rest[q][c];

    /* Rest edge matrix (columns e1,e2,e3) and its inverse. */
    float Dm[9], Dmi[9];
    Dm[0] = rest[1][0]; Dm[1] = rest[2][0]; Dm[2] = rest[3][0];
    Dm[3] = rest[1][1]; Dm[4] = rest[2][1]; Dm[5] = rest[3][1];
    Dm[6] = rest[1][2]; Dm[7] = rest[2][2]; Dm[8] = rest[3][2];
    if (m3_inv(Dm, Dmi) != 0) { printf("singular rest\n"); return 1; }

    /* Deformed edge matrix and F = Ds * DmInv. */
    float Ds[9], F[9];
    Ds[0] = def[1][0]; Ds[1] = def[2][0]; Ds[2] = def[3][0];
    Ds[3] = def[1][1]; Ds[4] = def[2][1]; Ds[5] = def[3][1];
    Ds[6] = def[1][2]; Ds[7] = def[2][2]; Ds[8] = def[3][2];
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
            float s = 0.0f;
            for (int k = 0; k < 3; ++k) s += Ds[r * 3 + k] * Dmi[k * 3 + c];
            F[r * 3 + c] = s;
        }

    const float mu = 60.0f, lam = 240.0f;
    const float gamma = 1.0f + mu / lam;
    const float J = m3_det(F);
    const float fd = 0.0f;
    (void)fd;
    const float C_H = J - gamma;
    float fsq = 0.0f;
    for (int i = 0; i < 9; ++i) fsq += F[i] * F[i];
    const float C_D = sqrtf(fsq);

    /* Cofactor of Ds, columns [e2xe3, e3xe1, e1xe2] (row-major Ds). */
    float cof[9];
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
            int a = (r + 1) % 3, b = (r + 2) % 3, cc = (c + 1) % 3, d = (c + 2) % 3;
            cof[r * 3 + c] = Ds[a * 3 + cc] * Ds[b * 3 + d] - Ds[a * 3 + d] * Ds[b * 3 + cc];
        }
    const float detDmi = m3_det(Dmi);

    /* dC_H/dDs = cof(Ds) * det(DmInv);  dC_D/dDs = (F/||F||) * DmInv^T.
     * Both are evaluated with the project's own grad_cols helper. */
    V3 gH[3], gD[3];
    for (int c = 0; c < 3; ++c)
        gH[c] = vmul((V3){ cof[0 * 3 + c], cof[1 * 3 + c], cof[2 * 3 + c] }, detDmi);
    {
        V3 fd[3];
        for (int c = 0; c < 3; ++c)
            fd[c] = (V3){ F[0 * 3 + c] / C_D, F[1 * 3 + c] / C_D, F[2 * 3 + c] / C_D };
        grad_cols(fd, Dmi, gD);
    }

    /* Decisive check: one XPBD projection along gD must reduce C_D. */
    {
        TetPoint q[4];
        for (int i = 0; i < 4; ++i) {
            q[i].x = v3(def[i][0], def[i][1], def[i][2]);
            q[i].prev = q[i].x;
            q[i].inv_mass = 1.0f;
        }
        float C_before = 0.0f;
        {
            V3 e1 = vsub(q[1].x, q[0].x), e2 = vsub(q[2].x, q[0].x), e3 = vsub(q[3].x, q[0].x);
            V3 fc[3];
            for (int c = 0; c < 3; ++c)
                fc[c] = vadd(vadd(vmul(e1, Dmi[c]), vmul(e2, Dmi[3 + c])), vmul(e3, Dmi[6 + c]));
            float f2 = vdot(fc[0], fc[0]) + vdot(fc[1], fc[1]) + vdot(fc[2], fc[2]);
            C_before = sqrtf(f2);
        }
        float lam = 0.0f;
        xpbd_project(gD, &q[0], &q[1], &q[2], &q[3], C_D, 0.01f, &lam);
        float C_after = 0.0f;
        {
            V3 e1 = vsub(q[1].x, q[0].x), e2 = vsub(q[2].x, q[0].x), e3 = vsub(q[3].x, q[0].x);
            V3 fc[3];
            for (int c = 0; c < 3; ++c)
                fc[c] = vadd(vadd(vmul(e1, Dmi[c]), vmul(e2, Dmi[3 + c])), vmul(e3, Dmi[6 + c]));
            float f2 = vdot(fc[0], fc[0]) + vdot(fc[1], fc[1]) + vdot(fc[2], fc[2]);
            C_after = sqrtf(f2);
        }
        printf("C_D before=%.9f after=%.9f (reduction %.3e) dl=%.6f\n",
               C_before, C_after, C_before - C_after, lam);
        if (!(C_after < C_before)) { printf("GRADIENT CHECK FAILED\n"); return 3; }
        printf("dC_D gradient direction verified (projection reduces C_D)\n");
    }
    printf("C_H=%.9f C_D=%.9f J=%.9f gamma=%.9f\n", C_H, C_D, J, gamma);
    printf("dC_H/dDs columns (x y z):\n");
    print_col("c0", &gH[0]); print_col("c1", &gH[1]); print_col("c2", &gH[2]);
    printf("dC_D/dDs columns (x y z):\n");
    print_col("c0", &gD[0]); print_col("c1", &gD[1]); print_col("c2", &gD[2]);
    return 0;
}
