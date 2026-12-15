// SPDX-License-Identifier: Apache-2.0
#pragma once

// Host-side AFI reader. Fortran owns the NWTC file cursor, diagnostics and
// registry allocations. Array storage is column-major and file indices start at 1.
extern "C" {
int ofk_afi_columns(int cm, int cpmin, int* lift, int* drag, int* moment, int* pressure) noexcept;

// Return the number of ordinary numeric records accepted. Resume with NWTC at
// the first record needing list-directed syntax, echo handling or diagnostics.
int ofk_afi_parse_polar(const char* records, int width, int rows, const int* columns,
                         int fields, double radians_per_degree, double* scratch,
                         double* alpha, double* coefs) noexcept;

void ofk_afi_read_row(const int* columns, const double* values, double radians_per_degree,
                      int row, int rows, double* alpha, double* coefs) noexcept;

void ofk_afi_check_polar(int rows, int data_columns, double pi, const double* alpha,
                         const double* coefs, int* constant, int* bad_endpoints) noexcept;

// Return a one-based index for a mismatched fixed property, its negative for
// a negative Reynolds number, or zero once the interpolation axis is populated.
int ofk_afi_axis(int tables, int mode, int linear_re, double* reynolds, const double* control,
                 double* axis) noexcept;

// A nonzero result delegates invalid grids to NWTC for its exact diagnostic.
int ofk_afi_build_splines(int order, int rows, int columns, const double* alpha,
                          const double* coefs, double* splines) noexcept;
}
