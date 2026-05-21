/**
 * @brief 向量轮廓光栅化实现
 * @author Gemsea
 * @date 2024-01-01
 * @details 实现向量轮廓的光栅化渲染，将 GVF 向量轮廓数据转换为位图。
 *          支持 1bit 和 8bit 位深的抗锐齿渲染输出。
 *          基于 FreeType 的渲染算法实现。
 *          本文件基于 FreeType 光栅化算法实现，保留 FreeType 风格注释作为历史标记。
 */

#include "LiteTypeRaster.h"
#include "LiteType_Def.h"
#include "LiteTypeSystem.h"

#define lt_raster_memset   LT_MEMSET

#define LT_RASTER_ERR_INVALID_MODE      -2
#define LT_RASTER_ERR_INVALID_OUTLINE   -1
#define LT_RASTER_ERR_INVALID_ARGUMENT  -3
#define LT_RASTER_ERR_MEMORY_OVERFLOW   -4

#define LT_RASTER_DEFINE_OUTLINE_FUNCS( class_,               \
                                 move_to_, line_to_,   \
                                 conic_to_, cubic_to_, \
                                 shift_, delta_ )      \
          static const LT_Outline_Funcs class_ =       \
          {                                            \
            move_to_,                                  \
            line_to_,                                  \
            conic_to_,                                 \
            cubic_to_,                                 \
            shift_,                                    \
            delta_                                     \
         };

#ifndef LT_MEM_SET
#define LT_MEM_SET( d, s, c )  lt_raster_memset( d, s, c )
#endif

#ifndef LT_MEM_ZERO
#define LT_MEM_ZERO( dest, count )  LT_MEM_SET( dest, 0, count )
#endif

// 必须至少6位
#define PIXEL_BITS  8

#define ONE_PIXEL       ( 1L << PIXEL_BITS )
#define PIXEL_MASK      ( -1L << PIXEL_BITS )
#define TRUNC( x )      ( (LT_RasterCoord)( (x) >> PIXEL_BITS ) )
#define SUBPIXELS( x )  ( (LT_RasterPos)(x) << PIXEL_BITS )
#define FLOOR( x )      ( (x) & -ONE_PIXEL )
#define CEILING( x )    ( ( (x) + ONE_PIXEL - 1 ) & -ONE_PIXEL )
#define ROUND( x )      ( ( (x) + (ONE_PIXEL>>1) ) & -ONE_PIXEL )
#define UPSCALE( x )    ( (x) << ( PIXEL_BITS - 6 ) )
#define DOWNSCALE( x )  ( (x) >> ( PIXEL_BITS - 6 ) )
#define FRAC( x )       ( (x) & ( ONE_PIXEL - 1 ) )
#define COVERAGE_SHIFT  ( PIXEL_BITS * 2 + 1 - 8 )

#define IS_BOTTOM_OVERSHOOT( x )  ( (LT_RasterCoord)( CEILING( x ) - (x) ) >= ( ONE_PIXEL >> 1 ) )
#define IS_TOP_OVERSHOOT( x )     ( (LT_RasterCoord)( (x) - FLOOR( x ) ) >= ( ONE_PIXEL >> 1 ) )

// 不要将以下类型改为 LT_Int 或 LT_Pos，因为实验新算法时
// 可能需要将它们定义为 float 或 double
typedef LT_INT32  LT_RasterCoord;  // 整数扫描线/像素坐标
typedef LT_INT32  LT_RasterPos;    // 子像素坐标
typedef LT_INT32  LT_RasterArea;

// 单次扫描线回调中的最大扫描线段数
#define LT_RASTER_MAX_SPANS  32


typedef struct LT_RasterCell_*  LT_RasterCellPtr;

/**
 * @brief 单元格结构体，表示光栅化过程中的一个像素单元格
 */
typedef struct LT_RasterCell_
{
    LT_RasterPos   x;      // 与 LT_RasterWorker_.ex 相同
    LT_RasterCoord cover;  // 与 LT_RasterWorker_.cover 相同
    LT_RasterArea  area;
    LT_RasterCellPtr  next;
} LT_RasterCell_;

/**
 * @brief 工作线程结构体，存储光栅化过程中的所有状态
 */
typedef struct LT_RasterWorker_
{
    LT_RasterCoord  ex, ey;
    LT_RasterPos    min_ex, max_ex;
    LT_RasterPos    min_ey, max_ey;
    LT_RasterPos    count_ex, count_ey;

    LT_RasterArea   area;
    LT_RasterCoord  cover;
    int             invalid;

    LT_RasterCellPtr   cells;
    int             max_cells;
    int             num_cells;

    LT_RasterCoord  cx, cy;
    LT_RasterPos    x,  y;

    LT_RasterPos    last_ey;

    RST_Vector  bez_stack[32 * 3 + 1];
    int         lev_stack[32];

    LT_OutlineRec outline;
    LT_BitmapRec  target;
    LT_BBox     clip_box;

    LT_Span     gray_spans[LT_RASTER_MAX_SPANS];
    int         num_gray_spans;

    LT_Raster_Span_Func  render_span;
    void*                render_span_data;
    int                  span_y;

    int  band_size;
    int  band_shoot;
    int  conic_level;
    int  cubic_level;

    void*       buffer;
    LT_INT32    buffer_size;

    LT_RasterCellPtr*     ycells;
    LT_RasterPos       ycount;

} LT_RasterWorker_, *LT_RasterWorkerPtr;

/**
 * @brief 光栅器结构体，管理光栅化所需的资源和状态
 */
typedef struct LT_RasterRec_
{
    LT_Memory   ltMem;
    void*       buffer;
    LT_INT32    buffer_size;
    int         band_size;
    LT_RasterWorkerPtr     worker;
} LT_RasterRec_, *LT_RasterPtr;

/**
 * @brief 初始化单元格表
 * @param worker 工作线程
 * @param buffer 缓冲区指针
 * @param byte_size 缓冲区大小
 * @return 无
 */
static void
lt_raster_init_cells( LT_RasterWorkerPtr  worker, void*  buffer,
               LT_INT32            byte_size )
{
    worker->buffer      = buffer;
    worker->buffer_size = byte_size;

    worker->ycells      = (LT_RasterCellPtr*) buffer;
    worker->cells       = 0;
    worker->max_cells   = 0;
    worker->num_cells   = 0;
    worker->area        = 0;
    worker->cover       = 0;
    worker->invalid     = 1;
}


/**
 * @brief 计算轮廓的封闭盒
 * @param worker 工作线程
 * @return 无
 */
static void
lt_raster_compute_cbox( LT_RasterWorkerPtr worker )
{
    LT_Outline   outline = &worker->outline;
    LT_Vector*   vec     = outline->points;
    LT_Vector*   limit   = vec + outline->n_points;


    if ( outline->n_points <= 0 )
    {
        worker->min_ex = worker->max_ex = 0;
        worker->min_ey = worker->max_ey = 0;
        return;
    }

    worker->min_ex = worker->max_ex = vec->x;
    worker->min_ey = worker->max_ey = vec->y;

    vec++;

    for ( ; vec < limit; vec++ )
    {
        LT_RasterPos  x = vec->x;
        LT_RasterPos  y = vec->y;


        if ( x < worker->min_ex ) worker->min_ex = x;
        if ( x > worker->max_ex ) worker->max_ex = x;
        if ( y < worker->min_ey ) worker->min_ey = y;
        if ( y > worker->max_ey ) worker->max_ey = y;
    }

    // 将包围盒截断为整数像素
    // 轮廓点采用26.6定点格式（6位小数）
    worker->min_ex = worker->min_ex >> 6;
    worker->min_ey = worker->min_ey >> 6;
    worker->max_ex = ( worker->max_ex + 63 ) >> 6;
    worker->max_ey = ( worker->max_ey + 63 ) >> 6;
}

/**
 * @brief 查找当前位置的单元格
 * @param worker 工作线程
 * @param ret 错误码
 * @return 单元格指针
 */
static LT_RasterCellPtr lt_raster_find_cell( LT_RasterWorkerPtr worker, int *ret)
{
    LT_RasterCellPtr  *pcell, cell;
    LT_RasterPos    x = worker->ex;


    if ( x > worker->count_ex )
      x = worker->count_ex;

    pcell = &worker->ycells[worker->ey];
    for (;;)
    {
      cell = *pcell;
      if ( cell == 0 || cell->x > x )
        break;

      if ( cell->x == x )
        goto Exit;

      pcell = &cell->next;
    }

    if ( worker->num_cells >= worker->max_cells )
    {
        *ret = LT_RASTER_ERR_MEMORY_OVERFLOW;
        return cell;
    }
    //  LT_longjmp( worker->jump_buffer, 1 );

    cell        = worker->cells + worker->num_cells++;
    cell->x     = x;
    cell->area  = 0;
    cell->cover = 0;

    cell->next  = *pcell;
    *pcell      = cell;

  Exit:
    *ret = 0;
    return cell;
}


/**
 * @brief 记录当前单元格到单元格表
 * @param worker 工作线程
 * @return 0 表示成功，非0 表示内存溢出
 */
static int lt_raster_record_cell( LT_RasterWorkerPtr worker )
{
    if ( !worker->invalid && ( worker->area | worker->cover ) )
    {
        int ret;
        LT_RasterCellPtr  cell = lt_raster_find_cell( worker , &ret);
        if (ret != 0)
        {
            return ret;
        }

        cell->area  += worker->area;
        cell->cover += worker->cover;
    }
    return 0;
}


/**
 * @brief 设置当前单元格到新位置
 * @param worker 工作线程
 * @param ex 水平坐标
 * @param ey 垂直坐标
 * @return 0 表示成功
 */
static int lt_raster_set_cell( LT_RasterWorkerPtr  worker, LT_RasterCoord  ex, LT_RasterCoord  ey )
{
    // 将单元格指针移动到新位置。设置 invalid 标志表示该单元格
    // 不属于渲染阶段感兴趣的单元格。这意味着：
    //   - 新的垂直位置必须在 min_ey..max_ey-1 范围内
    //   - 新的水平位置必须严格小于 max_ex
    // 注意：如果单元格在裁剪区域左侧，则实际设置到 (min_ex-1) 水平位置

    // 裁剪区域左侧的所有单元格归入 min_ex - 1 水平位置
    ey -= worker->min_ey;

    if ( ex > worker->max_ex )
        ex = worker->max_ex;

    ex -= worker->min_ex;
    if ( ex < 0 )
        ex = -1;

    // 是否移动到不同的单元格？
    if ( ex != worker->ex || ey != worker->ey )
    {
        // 如果当前单元格有效则记录
        if ( !worker->invalid )
        {
            int nRet = lt_raster_record_cell(worker);
            if (0 != nRet)
            {
                return nRet;
            }
        }

        worker->area  = 0;
        worker->cover = 0;
    }

    worker->ex      = ex;
    worker->ey      = ey;
    worker->invalid = ( (unsigned)ey >= (unsigned)worker->count_ey ||
                              ex >= worker->count_ex           );
    return 0;
}

/**
 * @brief 在给定位置开始新的轮廓
 * @param worker 工作线程
 * @param ex 水平坐标
 * @param ey 垂直坐标
 * @return 0 表示成功
 */
static int lt_raster_start_cell( LT_RasterWorkerPtr  worker, LT_RasterCoord  ex, LT_RasterCoord  ey )
{
    if ( ex > worker->max_ex )
        ex = (LT_RasterCoord)( worker->max_ex -1 );

    if ( ex < worker->min_ex )
        ex = (LT_RasterCoord)( worker->min_ex - 1 );

    worker->area    = 0;
    worker->cover   = 0;
    worker->ex      = ex - worker->min_ex;
    worker->ey      = ey - worker->min_ey;
    worker->last_ey = SUBPIXELS( ey );
    worker->invalid = 0;

    return lt_raster_set_cell( worker, ex, ey );
}


/**
 * @brief 渲染一条扫描线为一个或多个单元格
 * @param worker 工作线程
 * @param ey 扫描线坐标
 * @param x1 起始点 x
 * @param y1 起始点 y
 * @param x2 终点 x
 * @param y2 终点 y
 * @return 0 表示成功
 */
static int lt_raster_render_scanline( LT_RasterWorkerPtr worker,
                                 LT_RasterCoord  ey,
                                 LT_RasterPos    x1,
                                 LT_RasterCoord  y1,
                                 LT_RasterPos    x2,
                                 LT_RasterCoord  y2 )
{
    LT_RasterCoord  ex1, ex2, fx1, fx2, delta, mod, lift, rem;
    LT_INT32    p, first, dx;
    int     incr;


    dx = x2 - x1;

    ex1 = TRUNC( x1 );
    ex2 = TRUNC( x2 );
    fx1 = (LT_RasterCoord)( x1 - SUBPIXELS( ex1 ) );
    fx2 = (LT_RasterCoord)( x2 - SUBPIXELS( ex2 ) );

    // 简单情况，经常发生
    if ( y1 == y2 )
    {
        return lt_raster_set_cell( worker, ex2, ey );
    }

    // 所有内容位于单个单元格中，简单处理
    if ( ex1 == ex2 )
    {
        delta      = y2 - y1;
        worker->area  += (LT_RasterArea)(( fx1 + fx2 ) * delta);
        worker->cover += delta;
        return 0;
    }

    // 需要在同一扫描线上渲染一系列相邻单元格
    p     = ( ONE_PIXEL - fx1 ) * ( y2 - y1 );
    first = ONE_PIXEL;
    incr  = 1;

    if ( dx < 0 )
    {
        p     = fx1 * ( y2 - y1 );
        first = 0;
        incr  = -1;
        dx    = -dx;
    }

    delta = (LT_RasterCoord)( p / dx );
    mod   = (LT_RasterCoord)( p % dx );
    if ( mod < 0 )
    {
        delta--;
        mod += (LT_RasterCoord)dx;
    }

    worker->area  += (LT_RasterArea)(( fx1 + first ) * delta);
    worker->cover += delta;

    ex1 += incr;
    if (0 != lt_raster_set_cell( worker, ex1, ey ))
    {
        return -1;
    }

    y1  += delta;

    if ( ex1 != ex2 )
    {
        p    = ONE_PIXEL * ( y2 - y1 + delta );
        lift = (LT_RasterCoord)( p / dx );
        rem  = (LT_RasterCoord)( p % dx );
        if ( rem < 0 )
        {
            lift--;
            rem += (LT_RasterCoord)dx;
        }

        mod -= (int)dx;

        while ( ex1 != ex2 )
        {
            delta = lift;
            mod  += rem;
            if ( mod >= 0 )
            {
              mod -= (LT_RasterCoord)dx;
              delta++;
            }

            worker->area  += (LT_RasterArea)(ONE_PIXEL * delta);
            worker->cover += delta;
            y1        += delta;
            ex1       += incr;
            if (0 != lt_raster_set_cell( worker, ex1, ey ))
            {
                return -1;
            }
        }
    }

    delta      = y2 - y1;
    worker->area  += (LT_RasterArea)(( fx2 + ONE_PIXEL - first ) * delta);
    worker->cover += delta;
    return 0;
}


/**
 * @brief 渲染一条线段为一系列扫描线
 * @param worker 工作线程
 * @param to_x 终点 x
 * @param to_y 终点 y
 * @return 0 表示成功
 */
static int lt_raster_render_line( LT_RasterWorkerPtr  worker, LT_RasterPos  to_x, LT_RasterPos  to_y )
{
    LT_RasterCoord  ey1, ey2, fy1, fy2, mod;
    LT_RasterPos    dx, dy, x, x2;
    LT_INT32    p, first;
    int     delta, rem, lift, incr;
    int     nRet = 0;

    ey1 = TRUNC( worker->last_ey );
    ey2 = TRUNC( to_y );     // if (ey2 >= worker->max_ey) ey2 = worker->max_ey-1;
    fy1 = (LT_RasterCoord)( worker->y - worker->last_ey );
    fy2 = (LT_RasterCoord)( to_y - SUBPIXELS( ey2 ) );

    dx = to_x - worker->x;
    dy = to_y - worker->y;

    // XXX: 应该处理 dx == 0 的简单情况，因为这种情况经常发生！

    // 执行垂直裁剪
    {
        LT_RasterCoord  min, max;

        min = ey1;
        max = ey2;
        if ( ey1 > ey2 )
        {
            min = ey2;
            max = ey1;
        }
        if ( min >= worker->max_ey || max < worker->min_ey )
            goto End;
    }

    // 所有内容在同一扫描线上
    if ( ey1 == ey2 )
    {
        nRet = lt_raster_render_scanline( worker, ey1, worker->x, fy1, to_x, fy2 );
        if (nRet != 0)
        {
            return nRet;
        }
        goto End;
    }

    // 垂直线 - 避免调用 lt_raster_render_scanline
    incr = 1;

    if ( dx == 0 )
    {
        LT_RasterCoord  ex     = TRUNC( worker->x );
        LT_RasterCoord  two_fx = (LT_RasterCoord)( ( worker->x - SUBPIXELS( ex ) ) << 1 );
        LT_RasterArea   area;

        first = ONE_PIXEL;
        if ( dy < 0 )
        {
            first = 0;
            incr  = -1;
        }

        delta      = (int)( first - fy1 );
        worker->area  += (LT_RasterArea)two_fx * delta;
        worker->cover += delta;
        ey1       += incr;

        nRet = lt_raster_set_cell( worker, ex, ey1 );
        if (nRet != 0)
        {
            return nRet;
        }

        delta = (int)( first + first - ONE_PIXEL );
        area  = (LT_RasterArea)two_fx * delta;
        while ( ey1 != ey2 )
        {
            worker->area  += area;
            worker->cover += delta;
            ey1       += incr;

            nRet = lt_raster_set_cell( worker, ex, ey1 );
            if (nRet != 0)
            {
                return nRet;
            }
        }

        delta      = (int)( fy2 - ONE_PIXEL + first );
        worker->area  += (LT_RasterArea)two_fx * delta;
        worker->cover += delta;
        goto End;
    }

    // 需要渲染多条扫描线
    p     = ( ONE_PIXEL - fy1 ) * dx;
    first = ONE_PIXEL;
    incr  = 1;

    if ( dy < 0 )
    {
        p     = fy1 * dx;
        first = 0;
        incr  = -1;
        dy    = -dy;
    }

    delta = (int)( p / dy );
    mod   = (int)( p % dy );
    if ( mod < 0 )
    {
        delta--;
        mod += (LT_RasterCoord)dy;
    }

    x = worker->x + delta;
    nRet = lt_raster_render_scanline( worker, ey1, worker->x, fy1, x, (LT_RasterCoord)first );
    if (nRet != 0)
    {
        return nRet;
    }

    ey1 += incr;
    nRet = lt_raster_set_cell( worker, TRUNC( x ), ey1 );
    if (nRet != 0)
    {
        return nRet;
    }

    if ( ey1 != ey2 )
    {
        p     = ONE_PIXEL * dx;
        lift  = (int)( p / dy );
        rem   = (int)( p % dy );
        if ( rem < 0 )
        {
            lift--;
            rem += (int)dy;
        }
        mod -= (int)dy;

        while ( ey1 != ey2 )
        {
            delta = lift;
            mod  += rem;
            if ( mod >= 0 )
            {
                mod -= (int)dy;
                delta++;
            }

            x2 = x + delta;
            nRet = lt_raster_render_scanline( worker, ey1, x,
                                       (LT_RasterCoord)( ONE_PIXEL - first ), x2,
                                       (LT_RasterCoord)first );
            if (nRet != 0)
            {
                return nRet;
            }
            x = x2;

            ey1 += incr;
            nRet = lt_raster_set_cell( worker, TRUNC( x ), ey1 );
            if (nRet != 0)
            {
                return nRet;
            }
        }
    }

    nRet = lt_raster_render_scanline( worker, ey1, x,
                                   (LT_RasterCoord)( ONE_PIXEL - first ), to_x,
                                   fy2 );

  End:
    worker->x       = to_x;
    worker->y       = to_y;
    worker->last_ey = SUBPIXELS( ey2 );
    return nRet;
}


/**
 * @brief 二次贝塞尔曲线二分法分割
 * @param base 曲线控制点数组
 * @return 无
 */
static void lt_raster_split_conic( RST_Vector*  base )
{
    LT_RasterPos  a, b;


    base[4].x = base[2].x;
    a = base[0].x + base[1].x;
    b = base[1].x + base[2].x;
    base[3].x = b >> 1;
    base[2].x = ( a + b ) >> 2;
    base[1].x = a >> 1;

    base[4].y = base[2].y;
    a = base[0].y + base[1].y;
    b = base[1].y + base[2].y;
    base[3].y = b >> 1;
    base[2].y = ( a + b ) >> 2;
    base[1].y = a >> 1;
}


/**
 * @brief 渲染二次贝塞尔曲线
 * @param worker 工作线程
 * @param control 控制点
 * @param to 终点
 * @return 0 表示成功
 */
static int lt_raster_render_conic( LT_RasterWorkerPtr  worker, const RST_Vector*  control, const RST_Vector*  to )
{
    LT_RasterPos        dx, dy;
    int         top, level;
    int*        levels;
    RST_Vector*  arc;
    int         nRet = 0;


    dx = DOWNSCALE( worker->x ) + to->x - ( control->x << 1 );
    if ( dx < 0 )
        dx = -dx;
    dy = DOWNSCALE( worker->y ) + to->y - ( control->y << 1 );
    if ( dy < 0 )
        dy = -dy;
    if ( dx < dy )
        dx = dy;

    level = 1;
    dx = dx / worker->conic_level;
    while ( dx > 0 )
    {
        dx >>= 2;
        level++;
    }

    // 加速的快捷方式
    if ( level <= 1 )
    {
        // 直接计算中点以避免调用 lt_raster_split_conic()
        LT_RasterPos  to_x, to_y, mid_x, mid_y;

        to_x  = UPSCALE( to->x );
        to_y  = UPSCALE( to->y );
        mid_x = ( worker->x + to_x + 2 * UPSCALE( control->x ) ) / 4;
        mid_y = ( worker->y + to_y + 2 * UPSCALE( control->y ) ) / 4;

        nRet = lt_raster_render_line( worker, mid_x, mid_y );
        if (nRet != 0)
        {
            return nRet;
        }
        nRet = lt_raster_render_line( worker, to_x, to_y );
        return nRet;
    }

    arc       = worker->bez_stack;
    levels    = worker->lev_stack;
    top       = 0;
    levels[0] = level;

    arc[0].x = UPSCALE( to->x );
    arc[0].y = UPSCALE( to->y );
    arc[1].x = UPSCALE( control->x );
    arc[1].y = UPSCALE( control->y );
    arc[2].x = worker->x;
    arc[2].y = worker->y;

    while ( top >= 0 )
    {
        level = levels[top];
        if ( level > 1 )
        {
            // 检查弧线是否穿过当前带区
            LT_RasterPos  min, max, y;


            min = max = arc[0].y;

            y = arc[1].y;
            if ( y < min ) min = y;
            if ( y > max ) max = y;

            y = arc[2].y;
            if ( y < min ) min = y;
            if ( y > max ) max = y;

            if ( TRUNC( min ) >= worker->max_ey || TRUNC( max ) < worker->min_ey )
              goto Draw;

            lt_raster_split_conic( arc );
            arc += 2;
            top++;
            levels[top] = levels[top - 1] = level - 1;
            continue;
        }

    Draw:
        {
            LT_RasterPos  to_x, to_y, mid_x, mid_y;


            to_x  = arc[0].x;
            to_y  = arc[0].y;
            mid_x = ( worker->x + to_x + 2 * arc[1].x ) / 4;
            mid_y = ( worker->y + to_y + 2 * arc[1].y ) / 4;

            nRet = lt_raster_render_line( worker, mid_x, mid_y );
            if (nRet != 0)
            {
                return nRet;
            }
            nRet = lt_raster_render_line( worker, to_x, to_y );
            if (nRet != 0)
            {
                return nRet;
            }
            top--;
            arc -= 2;
        }
    }
    return nRet;
}


/**
 * @brief 三次贝塞尔曲线二分法分割
 * @param base 曲线控制点数组
 * @return 无
 */
static void lt_raster_split_cubic( RST_Vector*  base )
{
    LT_RasterPos  a, b, c;


    base[6].x = base[3].x;
    a = base[0].x + base[1].x;
    b = base[1].x + base[2].x;
    c = base[2].x + base[3].x;
    base[5].x = c >> 1;
    c += b;
    base[4].x = c >> 2;
    base[1].x = a >> 1;
    a += b;
    base[2].x = a >> 2;
    base[3].x = ( a + c ) >> 3;

    base[6].y = base[3].y;
    a = base[0].y + base[1].y;
    b = base[1].y + base[2].y;
    c = base[2].y + base[3].y;
    base[5].y = c >> 1;
    c += b;
    base[4].y = c >> 2;
    base[1].y = a >> 1;
    a += b;
    base[2].y = a >> 2;
    base[3].y = ( a + c ) >> 3;
}


/**
 * @brief 渲染三次贝塞尔曲线
 * @param worker 工作线程
 * @param control1 控制点1
 * @param control2 控制点2
 * @param to 终点
 * @return 0 表示成功
 */
static int lt_raster_render_cubic( LT_RasterWorkerPtr  worker,
                              const RST_Vector*  control1,
                              const RST_Vector*  control2,
                              const RST_Vector*  to )
{
    LT_RasterPos        dx, dy, da, db;
    int         top, level;
    int*        levels;
    RST_Vector*  arc;
    int nRet = 0;


    dx = DOWNSCALE( worker->x ) + to->x - ( control1->x << 1 );
    if ( dx < 0 )
        dx = -dx;
    dy = DOWNSCALE( worker->y ) + to->y - ( control1->y << 1 );
    if ( dy < 0 )
        dy = -dy;
    if ( dx < dy )
        dx = dy;
    da = dx;

    dx = DOWNSCALE( worker->x ) + to->x - 3 * ( control1->x + control2->x );
    if ( dx < 0 )
        dx = -dx;
    dy = DOWNSCALE( worker->y ) + to->y - 3 * ( control1->y + control2->y );
    if ( dy < 0 )
        dy = -dy;
    if ( dx < dy )
        dx = dy;
    db = dx;

    level = 1;
    da    = da / worker->cubic_level;
    db    = db / worker->conic_level;
    while ( da > 0 || db > 0 )
    {
        da >>= 2;
        db >>= 3;
        level++;
    }

    if ( level <= 1 )
    {
        LT_RasterPos   to_x, to_y, mid_x, mid_y;


        to_x  = UPSCALE( to->x );
        to_y  = UPSCALE( to->y );
        mid_x = ( worker->x + to_x +
                3 * UPSCALE( control1->x + control2->x ) ) / 8;
        mid_y = ( worker->y + to_y +
                3 * UPSCALE( control1->y + control2->y ) ) / 8;

        nRet = lt_raster_render_line( worker, mid_x, mid_y );
        if (nRet != 0)
        {
            return nRet;
        }
        nRet = lt_raster_render_line( worker, to_x, to_y );
        return nRet;
    }

    arc      = worker->bez_stack;
    arc[0].x = UPSCALE( to->x );
    arc[0].y = UPSCALE( to->y );
    arc[1].x = UPSCALE( control2->x );
    arc[1].y = UPSCALE( control2->y );
    arc[2].x = UPSCALE( control1->x );
    arc[2].y = UPSCALE( control1->y );
    arc[3].x = worker->x;
    arc[3].y = worker->y;

    levels    = worker->lev_stack;
    top       = 0;
    levels[0] = level;

    while ( top >= 0 )
    {
      level = levels[top];
      if ( level > 1 )
      {
        // 检查弧线是否穿过当前带区
        LT_RasterPos  min, max, y;


        min = max = arc[0].y;
        y = arc[1].y;
        if ( y < min ) min = y;
        if ( y > max ) max = y;
        y = arc[2].y;
        if ( y < min ) min = y;
        if ( y > max ) max = y;
        y = arc[3].y;
        if ( y < min ) min = y;
        if ( y > max ) max = y;
        if ( TRUNC( min ) >= worker->max_ey || TRUNC( max ) < worker->min_ey )
          goto Draw;
        lt_raster_split_cubic( arc );
        arc += 3;
        top ++;
        levels[top] = levels[top - 1] = level - 1;
        continue;
      }

    Draw:
      {
        LT_RasterPos  to_x, to_y, mid_x, mid_y;


        to_x  = arc[0].x;
        to_y  = arc[0].y;
        mid_x = ( worker->x + to_x + 3 * ( arc[1].x + arc[2].x ) ) / 8;
        mid_y = ( worker->y + to_y + 3 * ( arc[1].y + arc[2].y ) ) / 8;

        nRet = lt_raster_render_line( worker, mid_x, mid_y );
        if (nRet != 0)
        {
            return nRet;
        }
        nRet = lt_raster_render_line( worker, to_x, to_y );
        if (nRet != 0)
        {
            return nRet;
        }
        top --;
        arc -= 3;
      }
    }

    return nRet;
}



/**
 * @brief 移动到新的轮廓起始点
 * @param to 目标位置
 * @param worker 工作线程
 * @return 0 表示成功
 */
static int lt_raster_move_to( const RST_Vector*  to, LT_RasterWorkerPtr worker )
{
    LT_RasterPos  x, y;
    int error;

    // 如果存在当前单元格则记录
    error = lt_raster_record_cell( worker );
    if (error != 0)
    {
        return error;
    }

    // 移动到新位置
    x = UPSCALE( to->x );
    y = UPSCALE( to->y );

    error = lt_raster_start_cell( worker, TRUNC( x ), TRUNC( y ) );
    if (error != 0)
    {
        return error;
    }
    worker->x = x;
    worker->y = y;
    return 0;
}


/**
 * @brief 渲染线段到目标点
 * @param to 目标位置
 * @param worker 工作线程
 * @return 0 表示成功
 */
static int lt_raster_line_to( const RST_Vector*  to, LT_RasterWorkerPtr worker )
{
    return lt_raster_render_line( worker, UPSCALE( to->x ), UPSCALE( to->y ) );
}


/**
 * @brief 渲染二次贝塞尔曲线到目标点
 * @param control 控制点
 * @param to 目标位置
 * @param worker 工作线程
 * @return 0 表示成功
 */
static int lt_raster_conic_to( const RST_Vector*  control,
                          const RST_Vector*  to,
                          LT_RasterWorkerPtr           worker )
{
    return lt_raster_render_conic( worker, control, to );
}


/**
 * @brief 渲染三次贝塞尔曲线到目标点
 * @param control1 控制点1
 * @param control2 控制点2
 * @param to 目标位置
 * @param worker 工作线程
 * @return 0 表示成功
 */
static int lt_raster_cubic_to( const RST_Vector*  control1,
                          const RST_Vector*  control2,
                          const RST_Vector*  to,
                          LT_RasterWorkerPtr           worker )
{
    return lt_raster_render_cubic( worker, control1, control2, to );
}


/**
 * @brief 渲染一组扫描线段到位图缓冲区
 * @param y 扫描线坐标
 * @param count 扫描线段数
 * @param spans 扫描线段数组
 * @param worker 工作线程
 * @return 无
 */
static void lt_raster_render_span( int             y,
                              int             count,
                              const LT_Span*  spans,
                              LT_RasterWorkerPtr         worker )
{
    LT_BYTE*  p;
    LT_Bitmap       map = &worker->target;


    // 首先计算扫描线偏移
#if 1
    p = (LT_BYTE*)map->buffer + y * map->pitch;
#else
    p = (LT_BYTE*)map->buffer - y * map->pitch;
    if ( map->pitch >= 0 )
        p += ( map->height - 1 ) * map->pitch;
#endif
    for ( ; count > 0; count--, spans++ )
    {
        LT_BYTE  coverage = spans->coverage;

        if ( coverage )
        {
            // 对于短扫描线段，直接赋值比调用 memset 更快，
            // 主要因为函数调用开销
            if ( spans->len >= 8 )
                LT_MEM_SET( p + spans->x, (LT_BYTE)coverage, spans->len );
            else
            {
                LT_BYTE*  q = p + spans->x;

                switch (spans->len) {
                case 7: *q++ = (LT_BYTE)coverage;
                case 6: *q++ = (LT_BYTE)coverage;
                case 5: *q++ = (LT_BYTE)coverage;
                case 4: *q++ = (LT_BYTE)coverage;
                case 3: *q++ = (LT_BYTE)coverage;
                case 2: *q++ = (LT_BYTE)coverage;
                case 1: *q   = (LT_BYTE)coverage;
                default:
                    break;
                }
            }
        }
    }
}


/**
 * @brief 渲染水平扫描线段
 * @param worker 工作线程
 * @param x 起始 x
 * @param y 扫描线 y
 * @param area 覆盖面积
 * @param acount 像素数
 * @return 无
 */
static void lt_raster_hline( LT_RasterWorkerPtr  worker, LT_RasterCoord  x,
                        LT_RasterCoord  y,
                        LT_RasterPos    area,
                        LT_RasterCoord  acount )
{
    LT_Span*  span;
    int       count;
    int       coverage;


    // 根据轮廓填充规则计算覆盖度
    // 覆盖百分比为 area/(PIXEL_BITS*PIXEL_BITS*2)
    coverage = (int)( ( area + ( 1L << ( COVERAGE_SHIFT - 1 ) ) ) >> COVERAGE_SHIFT );
    // 使用范围 0..256
    if ( coverage < 0 )
        coverage = -coverage;

    // 正常非零绕组规则
    if ( coverage >= 256 )
        coverage = 255;

    y += (LT_RasterCoord)worker->min_ey;
    x += (LT_RasterCoord)worker->min_ex;

    // LT_Span.x 是16位 LT_INT16，需适当限制坐标
    if ( x >= 32767 )
        x = 32767;

    // LT_Span.y 是整数，需适当限制坐标
    //if ( y >= LT_INT_MAX )
    //  y = LT_INT_MAX;

    if ( coverage )
    {
      // 检查是否可以将此扫描线段添加到当前列表
      count = worker->num_gray_spans;
      span  = worker->gray_spans + count - 1;
      if ( count > 0                          &&
           worker->span_y == y                    &&
           (int)span->x + span->len == (int)x &&
           span->coverage == coverage         )
      {
        span->len = (LT_UINT16)( span->len + acount );
        return;
      }

      if ( worker->span_y != y || count >= LT_RASTER_MAX_SPANS )
      {
        if ( worker->render_span && count > 0 )
          worker->render_span( worker->span_y, count, worker->gray_spans,
                           worker->render_span_data );

        worker->num_gray_spans = 0;
        worker->span_y         = (int)y;

        count = 0;
        span  = worker->gray_spans;
      }
      else
        span++;

      // 向当前列表添加灰色扫描线段
      span->x        = (LT_INT16)x;
      span->len      = (LT_UINT16)acount;
      span->coverage = (LT_BYTE)coverage;

      worker->num_gray_spans++;
    }
}

/**
 * @brief 扫描所有单元格并输出扫描线
 * @param worker 工作线程
 * @param target 目标位图
 * @return 无
 */
static void lt_raster_sweep( LT_RasterWorkerPtr  worker, const LT_Bitmap target )
{
    int  yindex;
    LT_RasterPos  half_pixel = ONE_PIXEL >> 1;

    if ( worker->num_cells == 0 )
      return;

    worker->num_gray_spans = 0;

    for ( yindex = 0; yindex < worker->ycount; yindex++ )
    {
      LT_RasterCellPtr   cell  = worker->ycells[yindex];
      LT_RasterCoord  cover = 0;
      LT_RasterCoord  x     = 0;


      for ( ; cell != 0; cell = cell->next )
      {
        LT_RasterPos  area;


        if ( cell->x > x && cover != 0 )
          lt_raster_hline( worker, x, yindex, cover * ( ONE_PIXEL * 2 ),
                      cell->x - x );

        cover += cell->cover;
        area   = cover * ( ONE_PIXEL * 2 ) - cell->area;

        if ( area != 0 && cell->x >= 0 )
          lt_raster_hline( worker, cell->x, yindex, area, 1 );
        else if ( area == 0 && cover != 0 && cell->x >= 0 )
          lt_raster_hline( worker, cell->x, yindex, half_pixel, 1 );

        x = cell->x + 1;
      }

      if ( cover != 0 )
        lt_raster_hline( worker, x, yindex, cover * ( ONE_PIXEL * 2 ),
                    worker->count_ex - x );
    }

    if ( worker->render_span && worker->num_gray_spans > 0 )
      worker->render_span( worker->span_y, worker->num_gray_spans,
                       worker->gray_spans, worker->render_span_data );
}

/**
 * @brief 分解轮廓为线段和贝塞尔曲线段
 * @param outline 轮廓指针
 * @param func_interface 回调函数接口
 * @param user 用户数据
 * @return 0 表示成功，非0 表示错误码
 */
static int lt_raster_outline_decompose( const LT_Outline         outline,
                                 const LT_Outline_Funcs*  func_interface,
                                 void*                    user )
{
#undef SCALED
#define SCALED( x )  ( ( (x) << shift ) - delta )

    RST_Vector   v_last;
    RST_Vector   v_control;
    RST_Vector   v_start;

    LT_Vector*  point;
    LT_Vector*  limit;
    LT_BYTE*    tags;

    int         error;

    int   n;         // 轮廓中轮廓线的索引
    int   first;     // 轮廓中第一个点的索引
    LT_BYTE  tag;       // 当前点的状态

    int   shift;
    LT_RasterPos  delta;


    if ( !outline || !func_interface )
      return LT_RASTER_ERR_INVALID_ARGUMENT;

    shift = func_interface->shift;
    delta = func_interface->delta;
    first = 0;

    for ( n = 0; n < outline->n_contours; n++ )
    {
      int  last;  // 轮廓中最后一个点的索引

      last  = outline->contours[n];
      if ( last < 0 )
        goto Invalid_Outline;
      limit = outline->points + last;

      v_start.x = SCALED( outline->points[first].x );
      v_start.y = SCALED( outline->points[first].y );

      v_last.x = SCALED( outline->points[last].x );
      v_last.y = SCALED( outline->points[last].y );

      v_control = v_start;

      point = outline->points + first;
      tags  = outline->tags   + first;
      tag   = LT_CURVE_TAG( tags[0] );

      // 轮廓不能以三次控制点开始！
      if ( tag == LT_CURVE_TAG_CUBIC )
        goto Invalid_Outline;

      // 检查第一个点以确定起点
      if ( tag == LT_CURVE_TAG_CONIC )
      {
        // 第一个点是二次控制点，确实会出现这种情况
        if ( LT_CURVE_TAG( outline->tags[last] ) == LT_CURVE_TAG_ON )
        {
          // 如果最后一个点在曲线上则从该点开始
          v_start = v_last;
          limit--;
        }
        else
        {
          // 如果首尾点都是二次控制点，则从中点开始并记录其位置用于闭合
          v_start.x = ( v_start.x + v_last.x ) / 2;
          v_start.y = ( v_start.y + v_last.y ) / 2;

          v_last = v_start;
        }
        point--;
        tags--;
      }
      error = func_interface->move_to( &v_start, user );
      if ( error )
        goto Exit;

      while ( point < limit )
      {
        point++;
        tags++;

        tag = LT_CURVE_TAG( tags[0] );
        switch ( tag )
        {
        case LT_CURVE_TAG_ON:  // 发出单个 line_to
          {
            RST_Vector  vec;


            vec.x = SCALED( point->x );
            vec.y = SCALED( point->y );
            error = func_interface->line_to( &vec, user );
            if ( error )
              goto Exit;
            continue;
          }

        case LT_CURVE_TAG_CONIC:  // 处理二次曲线弧
          v_control.x = SCALED( point->x );
          v_control.y = SCALED( point->y );

        Do_Conic:
          if ( point < limit )
          {
            RST_Vector  vec;
            RST_Vector  v_middle;


            point++;
            tags++;
            tag = LT_CURVE_TAG( tags[0] );

            vec.x = SCALED( point->x );
            vec.y = SCALED( point->y );

            if ( tag == LT_CURVE_TAG_ON )
            {
              error = func_interface->conic_to( &v_control, &vec, user );
              if ( error )
                goto Exit;
              continue;
            }

            if ( tag != LT_CURVE_TAG_CONIC )
              goto Invalid_Outline;

            v_middle.x = ( v_control.x + vec.x ) / 2;
            v_middle.y = ( v_control.y + vec.y ) / 2;
            error = func_interface->conic_to( &v_control, &v_middle, user );
            if ( error )
              goto Exit;

            v_control = vec;
            goto Do_Conic;
          }

          error = func_interface->conic_to( &v_control, &v_start, user );
          goto Close;

        default:  // LT_CURVE_TAG_CUBIC
          {
            RST_Vector  vec1, vec2;


            if ( point + 1 > limit                             ||
                 LT_CURVE_TAG( tags[1] ) != LT_CURVE_TAG_CUBIC )
              goto Invalid_Outline;

            point += 2;
            tags  += 2;

            vec1.x = SCALED( point[-2].x );
            vec1.y = SCALED( point[-2].y );

            vec2.x = SCALED( point[-1].x );
            vec2.y = SCALED( point[-1].y );

            if ( point <= limit )
            {
              RST_Vector  vec;


              vec.x = SCALED( point->x );
              vec.y = SCALED( point->y );
              error = func_interface->cubic_to( &vec1, &vec2, &vec, user );
              if ( error )
                goto Exit;
              continue;
            }
            error = func_interface->cubic_to( &vec1, &vec2, &v_start, user );
            goto Close;
          }
        }
      }
      error = func_interface->line_to( &v_start, user );

   Close:
      if ( error )
        goto Exit;

      first = last + 1;
    }

    return 0;

  Exit:
    return error;

  Invalid_Outline:
    return LT_RASTER_ERR_INVALID_OUTLINE;
}

  typedef struct  LT_RasterBand_
  {
    LT_RasterPos  min, max;

  } LT_RasterBand_;

    LT_RASTER_DEFINE_OUTLINE_FUNCS(func_interface,
      (LT_Outline_MoveTo_Func) lt_raster_move_to,
      (LT_Outline_LineTo_Func) lt_raster_line_to,
      (LT_Outline_ConicTo_Func)lt_raster_conic_to,
      (LT_Outline_CubicTo_Func)lt_raster_cubic_to,
      0,
      0
    )

/**
 * @brief 内部字形光栅化转换
 * @param worker 工作线程
 * @return 0 表示成功
 */
static int lt_raster_convert_glyph_inner( LT_RasterWorkerPtr worker )
{
    volatile int  error = 0;
    error = lt_raster_outline_decompose( &worker->outline, &func_interface, worker );
    if (lt_raster_record_cell( worker ) != 0)
    {
        error = LT_RASTER_ERR_MEMORY_OVERFLOW;
    }

    return error;
}

/**
 * @brief 字形光栅化转换（带带区处理）
 * @param worker 工作线程
 * @return 0 表示成功
 */
  static int
  lt_raster_convert_glyph( LT_RasterWorkerPtr worker )
  {
    LT_RasterBand_            bands[40];
    LT_RasterBand_* volatile  band;
    int volatile     n, num_bands;
    LT_RasterPos volatile    min, max, max_y;
    LT_BBox*         clip;


    // 设置光栅器对象状态
    lt_raster_compute_cbox( worker );

    // 裁剪到目标位图，无需处理则退出
    clip = &worker->clip_box;

    if ( worker->max_ex <= clip->xMin || worker->min_ex >= clip->xMax ||
         worker->max_ey <= clip->yMin || worker->min_ey >= clip->yMax )
      return 0;

    if ( worker->min_ex < clip->xMin ) worker->min_ex = clip->xMin;
    if ( worker->min_ey < clip->yMin ) worker->min_ey = clip->yMin;

    if ( worker->max_ex > clip->xMax ) worker->max_ex = clip->xMax;
    if ( worker->max_ey > clip->yMax ) worker->max_ey = clip->yMax;

    worker->count_ex = worker->max_ex - worker->min_ex;
    worker->count_ey = worker->max_ey - worker->min_ey;

    // 用于加速贝塞尔曲线分解的简单启发式方法
    // 详见 lt_raster_render_conic() 和 lt_raster_render_cubic() 中的代码
    worker->conic_level = 32;
    worker->cubic_level = 16;

    {
      int  level = 0;


      if ( worker->count_ex > 24 || worker->count_ey > 24 )
        level++;
      if ( worker->count_ex > 120 || worker->count_ey > 120 )
        level++;

      worker->conic_level <<= level;
      worker->cubic_level <<= level;
    }

    // 设置垂直带区
    num_bands = (int)( ( worker->max_ey - worker->min_ey ) / worker->band_size );
    if ( num_bands == 0 )
      num_bands = 1;
    if ( num_bands >= 39 )
      num_bands = 39;

    worker->band_shoot = 0;

    min   = worker->min_ey;
    max_y = worker->max_ey;

    for ( n = 0; n < num_bands; n++, min = max )
    {
      max = min + worker->band_size;
      if ( n == num_bands - 1 || max > max_y )
        max = max_y;

      bands[0].min = min;
      bands[0].max = max;
      band         = bands;

      while ( band >= bands )
      {
        LT_RasterPos  bottom, top, middle;
        int   error;

        {
          LT_RasterCellPtr  cells_max;
          int    yindex;
          LT_INT32   cell_start, cell_end, cell_mod;


          worker->ycells = (LT_RasterCellPtr*)worker->buffer;
          worker->ycount = band->max - band->min;

          cell_start = sizeof(LT_RasterCellPtr) * worker->ycount;
          cell_mod   = cell_start % sizeof(LT_RasterCell_);
          if ( cell_mod > 0 )
            cell_start += sizeof ( LT_RasterCell_ ) - cell_mod;

          cell_end  = worker->buffer_size;
          cell_end -= cell_end % sizeof(LT_RasterCell_);

          cells_max = (LT_RasterCellPtr)( (LT_BYTE*)worker->buffer + cell_end );
          worker->cells = (LT_RasterCellPtr)( (LT_BYTE*)worker->buffer + cell_start );
          if ( worker->cells >= cells_max )
            goto ReduceBands;

          worker->max_cells = (int)(cells_max - worker->cells);
          if ( worker->max_cells < 2 )
            goto ReduceBands;

          for ( yindex = 0; yindex < worker->ycount; yindex++ )
            worker->ycells[yindex] = 0;
        }

        worker->num_cells = 0;
        worker->invalid   = 1;
        worker->min_ey    = band->min;
        worker->max_ey    = band->max;
        worker->count_ey  = band->max - band->min;

        error = lt_raster_convert_glyph_inner( worker );

        if ( !error )
        {
          lt_raster_sweep( worker, &worker->target );
          band--;
          continue;
        }
        else if ( error != LT_RASTER_ERR_MEMORY_OVERFLOW )
          return 1;

      ReduceBands:
        // 渲染池溢出，将渲染带区减半
        bottom = band->min;
        top    = band->max;
        middle = bottom + ( ( top - bottom ) >> 1 );

        // 单条扫描线过于复杂，可能存在问题
        if ( middle == bottom )
        {
          return 1;
        }

        if ( bottom-top >= worker->band_size )
          worker->band_shoot++;

        band[1].min = bottom;
        band[1].max = middle;
        band[0].min = middle;
        band[0].max = top;
        band++;
      }
    }

    if ( worker->band_shoot > 8 && worker->band_size > 16 )
      worker->band_size = worker->band_size / 2;

    return 0;
  }


/**
 * @brief 光栅化渲染主函数
 * @param raster 光栅器句柄
 * @param tobitmap 目标位图
 * @param fromoutline 输入轮廓
 * @return 0 表示成功，非0 表示错误码
 */
int LiteType_Raster_Render(LTHANDLE raster, LT_Bitmap tobitmap, LT_Outline fromoutline)
{
    LT_RasterPtr me = (LT_RasterPtr)raster;
    const LT_Outline  outline    = fromoutline;
    const LT_Bitmap   target_map = tobitmap;
    LT_RasterWorkerPtr worker;

    if ( !outline )
        return LT_RASTER_ERR_INVALID_OUTLINE;

    // 如果轮廓为空则立即返回
    if ( outline->n_points == 0 || outline->n_contours <= 0 )
        return 0;

    if ( !outline->contours || !outline->points )
        return LT_RASTER_ERR_INVALID_OUTLINE;

    if ( outline->n_points !=
           outline->contours[outline->n_contours - 1] + 1 )
        return LT_RASTER_ERR_INVALID_OUTLINE;

    worker = me->worker;

    if ( !target_map )
        return LT_RASTER_ERR_INVALID_ARGUMENT;

    // 无需处理
    if ( !target_map->width || !target_map->height )
        return 0;

    if ( !target_map->buffer || target_map->bitcount != 8 )
        return LT_RASTER_ERR_INVALID_ARGUMENT;

    // 此版本不支持单色渲染

    // 从目标位图计算裁剪框
    worker->clip_box.xMin = 0;
    worker->clip_box.yMin = 0;
    worker->clip_box.xMax = target_map->width;
    worker->clip_box.yMax = target_map->height;

    lt_raster_init_cells( worker, me->buffer, me->buffer_size );

    worker->outline        = *outline;
    worker->num_cells      = 0;
    worker->invalid        = 1;
    worker->band_size      = me->band_size;
    worker->num_gray_spans = 0;
    worker->target           = *target_map;
    worker->render_span      = (LT_Raster_Span_Func)lt_raster_render_span;
    worker->render_span_data = worker;

    return lt_raster_convert_glyph( worker );
}

/**
 * @brief 创建光栅器实例
 * @param library 字库句柄
 * @param nPoolSize 缓冲区大小
 * @return 光栅器句柄，失败返回 NULL
 */
LTHANDLE LiteType_Raster_New(LTHANDLE library, int nPoolSize)
{
    LT_Library ltLib = (LT_Library)library;
    LT_RasterPtr me;

    if (nPoolSize <= 0)
    {
        nPoolSize = DEFAULT_POOL_SIZE;
    }

    me = (LT_RasterPtr)LiteType_Malloc(ltLib->ltMem, (sizeof(LT_RasterRec_) + nPoolSize));
    if (me)
    {
        LT_BYTE *pBase = (LT_BYTE *)me + sizeof(LT_RasterRec_);
        me->ltMem = ltLib->ltMem;
        me->worker      = (LT_RasterWorkerPtr)(pBase);
        me->buffer      = pBase +
                              ( ( sizeof ( LT_RasterWorker_ ) + sizeof ( LT_RasterCell_ ) - 1 ) &
                                ~( sizeof ( LT_RasterCell_ ) - 1 ) );
        me->buffer_size = (LT_INT32)( ( pBase + nPoolSize ) -
                                    (LT_BYTE*)me->buffer ) &
                                      ~( sizeof ( LT_RasterCell_ ) - 1 );
        me->band_size   = (int)( me->buffer_size / (sizeof(LT_RasterCell_) * 8) );
    }
    return me;
}

/**
 * @brief 销毁光栅器实例
 * @param raster 光栅器句柄
 * @return 无
 */
void LiteType_Raster_Done(LTHANDLE raster)
{
    LT_RasterPtr me = (LT_RasterPtr)raster;
    LiteType_Free(me->ltMem, me);
}
