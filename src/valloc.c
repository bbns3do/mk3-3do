/******************************************************************************
 File: valloc.c

 Date: August 1994

 (C) Williams Entertainment

 Mortal Kombat III VRAM ALLOCATION
******************************************************************************/

/*** C Include files ***/
#include "../rt/rt_s255.h"
#include "system.h"
#ifdef RT214_BBOX
extern void bb214_mark(unsigned long);
#endif

#ifdef SONY_PSX
#include "mksony.h"
#endif /* SONY_PSX */

#include "mkbkgd.h"
#include "mkos.h"
#include "valloc.h"
#include "rt_native_effect44.h"
#include "rt_asset_audit.h"
#include "rt_fallback57.h"
#include "rt_pit65.h"

#ifdef RT57_PROBE_VRAM
void rt57_probe_vram(void)
{
    extern unsigned char blood_anims[];
    static OHEADER view;
#ifdef RT59_PROBE_TOASTY
    extern void *TOASTY[];
    memset(&view,0,sizeof(view));view.t_width=78;view.t_height=70;
    alloc_vram_mem((char*)TOASTY+16,&view,VCACHE_FAILED);
#else
    memset(&view,0,sizeof(view));view.t_width=2;view.t_height=5;
    rt57_file("TEST\\BLOOD.BIN",blood_anims,16384);
    alloc_vram_legacy(blood_anims+960,&view,VCACHE_FAILED);
#endif
}
#endif
#include "rt_native_sprite46.h"

/*** module specific ram variable ***/
static VPAGEINFO dyn_vram_pages[MAX_DYNAMIC_TPAGE];
static VMEMINFO dyn_vram_mem[MAX_DYNAMIC_TPAGE][MIN_VRAM_ALLOC_SIZE][MIN_VRAM_ALLOC_SIZE];

static short dyn_page_count;
static short dyn_start_page;				// round robin variable, used to start search on different page each call (speed opt)

/* magic, native preparations, legacy searches/probes, fallbacks, PLUT builds/hits */
volatile unsigned long rt41_stats[7] = { 0x56343153, 0, 0, 0, 0, 0, 0 };
extern int rt_blood41_source(const void *, int, int);

/******************************************************************************
 Function: WORD valloc_init(WORD *free_mem)

 By: David Schwartz

 Date: Jan 1995

 Parameters: free_mem - a list of texture pages to put in a dynamic memory (x,y),
 			 entry 0 is # of x,y pairs

 Returns:

 Description: 	initialize valloc/vfree routines and setup various data structures

 NOTE: there is no error checking done on the free_mem list.  Each entry in that list
 must be at the upper left hand corner of a valid tpage.  If not unpredictable results
 will happen when you use the various valloc/vfree functions
******************************************************************************/
WORD valloc_init(WORD *free_mem)
{
	short i,j,k;

	/* clear all dynamic vram memory */
	for (i=0;i<MIN_VRAM_ALLOC_SIZE;i++)
	{
		for (j=0;j<MIN_VRAM_ALLOC_SIZE;j++)
		{
			for (k=0;k<MAX_DYNAMIC_TPAGE;k++)
			{
				dyn_vram_mem[k][i][j].v_xyinfo=0;
			}
		}
	}

	dyn_page_count=0;
	i=*free_mem;
	free_mem++;

	/* init dynamic vram page lists */
	while (--i>=0)
	{
		if (dyn_page_count==MAX_DYNAMIC_TPAGE)
		{
#if VRAM_DEBUG
			vram_debug(VRAM_VALLOC_INIT_FAILED);
#endif
			return(VRAM_VALLOC_INIT_FAILED);
		}

		/* setup page info */
		dyn_vram_pages[dyn_page_count].vptr=&dyn_vram_mem[dyn_page_count][0][0];
		dyn_vram_pages[dyn_page_count].vbasex=*free_mem;
		dyn_vram_pages[dyn_page_count].vbasey=*(free_mem+1);
		dyn_vram_pages[dyn_page_count].vtpage=GetTPage(TEXTURE_MODE,TRANS_RATE,*free_mem,*(free_mem+1));

		/* next entry */
		dyn_page_count++;
		free_mem+=2;
 	}

	dyn_start_page=0;

	return(VRAM_VALLOC_OK);
}

/******************************************************************************
 Function: WORD valloc_rect(WORD width,WORD height,WORD *x_off,WORD *y_off)

 By: David Schwartz

 Date: Jan 1995

 Parameters:  width - width rectangle needed (pixels)
			  height - height of rectangle neede (pixels)

 Returns: tpage info
		  x_off - x offset in tpage
		  y_off - y offset in tpage

 Description:
******************************************************************************/
WORD valloc_rect(WORD width,WORD height,WORD *x_off,WORD *y_off)
{
	short i;
	short page=-1;

	/* normalize size */
	width=(width>>MIN_VRAM_ALLOC_SHIFT)+1;
	height=(height>>MIN_VRAM_ALLOC_SHIFT)+1;

	i=dyn_start_page;
	do
	{
		page=vscan_page(&dyn_vram_pages[i],width,height,x_off,y_off);
		i=(i+1)%dyn_page_count;

	}
	while(i!=dyn_start_page && page==-1);

	dyn_start_page=(dyn_start_page+1)%dyn_page_count;			// next round robin page

	if (page==-1)
	{
#if VRAM_DEBUG
		vram_debug(VRAM_VALLOC_NOSPACE);
#endif
		return(VRAM_VALLOC_NOSPACE);
	}
	else
	{
		return(page);
	}
}

/******************************************************************************
 Function: short vscan_page(VPAGEINFO *vptr,WORD width,WORD height,WORD *x_off,WORD *y_off)

 By: David Schwartz

 Date: Jan 1995

 Parameters:  vpptr - ptr to page info
 			  width - width rectangle needed (pixels)
			  height - height of rectangle neede (pixels)

 Returns: tpage info for found entry (-1 no area found on tpage)
		  x_off - x offset in tpage
		  y_off - y offset in tpage

 Description: 	scan an entire page to see if the requested block will fit
******************************************************************************/
short vscan_page(VPAGEINFO *vpptr,WORD width,WORD height,WORD *x_off,WORD *y_off)
{
	short xcount;
	short xstart,ystart;
	VMEMINFO *vmptr;

	vmptr=vpptr->vptr;							// retrieve ptr to start of vram alloc block page

	xstart=ystart=xcount=0;

	/* scan through page */
	while (ystart<(MIN_VRAM_ALLOC_SIZE-height))
	{
		/* see if start block is unused */
		if ((vmptr+(xstart+(ystart<<MIN_VRAM_ALLOC_SHIFT)))->v_xyinfo!=0)
		{
			/* block isn't available, skip to next start point search */
			xstart+=(vmptr+(xstart+(ystart<<MIN_VRAM_ALLOC_SHIFT)))->u.v_x;				// skip past allocated info
			if (xstart>=(MIN_VRAM_ALLOC_SIZE-width))
			{
				xstart=0;										// reset to start of line
				ystart++;										// move down to next line
			}
		}
		else
		{
			/* search for valid rectangle */
			if ((xcount=vsearch_rect((vmptr+(xstart+(ystart<<MIN_VRAM_ALLOC_SHIFT))),width,height))!=0)
			{
				/* search failed, so skip width of block */
				xstart+=xcount;
				if (xstart>=(MIN_VRAM_ALLOC_SIZE-width))
				{
					xstart=0;										// reset to start of line
					ystart++;										// move down to next line
				}
			}
			else
			{
				/* mark memory as being used */
				vmark_rect((vmptr+(xstart+(ystart<<MIN_VRAM_ALLOC_SHIFT))),width,height);
				/* we found a spot to place object */
				*x_off=xstart<<MIN_VRAM_ALLOC_SHIFT;				// compute abs offset
				*y_off=ystart<<MIN_VRAM_ALLOC_SHIFT;				// compute abs offset
				return(vpptr->vtpage);
			}
		}
	}

	return(-1);						// no room on tpage
}

/******************************************************************************
 Function: short vsearch_rect(VMEMINFO *vmptr,WORD width,WORD height);

 By: David Schwartz

 Date: Jan 1995

 Parameters:  vmptr - start of memory to search
			  width - width of memory needed
			  height - height of memory needed

 Returns: None

 Description: 	This routine scans the start of the memory to see if the rectangular
				area is free.  If it is it returns 0, if it isn't it returns the X coord
				of where a block was used.  This will allow us to skip that amount of searches
				since that rectangle is invalid.
******************************************************************************/
short vsearch_rect(VMEMINFO *vmptr,WORD width,WORD height)
{
	WORD i,j;

	for (j=0;j<height;j++)
	{
		for (i=0;i<width;i++ )
		{
			if ((vmptr+(i+(j<<MIN_VRAM_ALLOC_SHIFT)))->v_xyinfo!=0)
				return(i+1);				// return count in width that cant be used
		}
	}

	return(0);					// we have found our rect, notify caller
}

/******************************************************************************
 Function: void vmark_rect(VMEMINFO *vmptr,WORD width,WORD height);

 By: David Schwartz

 Date: Jan 1995

 Parameters:  vmptr - start of memory to mark
			  width - width of memory to mark
			  height - height of memory to mark

 Returns: None

 Description: 	This routine marks memory to indicate that it is in use.  It marks
			    the memory by supplying the xy dim of the allocated block
******************************************************************************/
void vmark_rect(VMEMINFO *vmptr,WORD width,WORD height)
{
	short i,j;
	VMEMINFO mark;

	mark.u.v_x=width;				// set mark info
	mark.u.v_y=height;

	/* mark memory */
	for (j=0;j<height;j++)
	{
		for (i=0;i<width;i++)
		{
			(vmptr+(i+(j<<MIN_VRAM_ALLOC_SHIFT)))->v_xyinfo=mark.v_xyinfo;
		}
	}

	return;
}

/******************************************************************************
 Function: WORD vfree_rect(WORD tpage,WORD x_off,WORD y_off)

 By: David Schwartz

 Date: Jan 1995

 Parameters:  tpage - which tpage to free from
			  x_off - xoffset within tpage
			  y_off - yoffset within tpage

 Returns: status of free
			VRAM_VALLOC_OK - no problems
			VRAM_VFREE_FAILED - tried to free a 0 size block

 Description: 	this routine will free a piece of vram memory.  Based on the tpage
				and x & y offsets, the routine will retrieve clear the marker area in
				vram_memory.
******************************************************************************/
WORD vfree_rect(WORD tpage,WORD x_off,WORD y_off)
{
	short xs,ys;
	short i,j;
	VMEMINFO *vmptr;
	VPAGEINFO *vpptr;

	/* scan page list to get correct ptr to vram mem */
	xs=0;
	vpptr=dyn_vram_pages;

	while (xs<dyn_page_count && vpptr->vtpage!=tpage)
	{
		xs++;
		vpptr++;
	};

	if (xs==dyn_page_count)
	{
#if VRAM_DEBUG
		vram_debug(VRAM_VFREE_TPAGE);
#endif
		return(VRAM_VFREE_TPAGE);
	}

	/* pos ptr to first block & retrieve size of allocated block */
	vmptr=vpptr->vptr;									// get ptr to vmem
	vmptr+=((y_off)+(x_off>>MIN_VRAM_ALLOC_SHIFT));

	xs=vmptr->u.v_x;				// xsize of alloc block
	ys=vmptr->u.v_y;				// ysize of alloc block


	if (xs==0 || ys==0)
	{
#if VRAM_DEBUG
		vram_debug(VRAM_VFREE_ZERO);
#endif
		return(VRAM_VFREE_ZERO);
	}

	/* erase block */
	for (j=0;j<ys;j++,vmptr+=(MIN_VRAM_ALLOC_SIZE-xs))
	{
		for (i=0;i<xs;i++,vmptr++)
		{
			vmptr->v_xyinfo=0;			// zero block
		}
	}

	return(VRAM_VALLOC_OK);
}

#if VRAM_DEBUG
/******************************************************************************
 Function: void vram_debug(WORD error)

 By: David Schwartz

 Date: Jan 1995

 Parameters: None

 Returns: None

 Description: 	debug error messages
******************************************************************************/
void vram_debug(WORD error)
{
	volatile short wait;

	switch (error)
	{
		case VRAM_VFREE_TPAGE:
			CPRT("TPAGE NOT FOUND DURING VFREE");
			break;
		case VRAM_VFREE_ZERO:
			CPRT("TRYING TO FREE ZERO SIZED BLOCK");
			break;
		case VRAM_VALLOC_INIT_FAILED:
			CPRT("RAN OUT OF TPAGES IN INIT");
			break;
		case VRAM_VALLOC_NOSPACE:
			CPRT("NO SPACE IN VRAM TO FIT REQUESTED RECT");
			break;
		default:
			CPRT("UNKNOWN VRAM ALLOC ERROR!");
			break;
	}

	wait=0;
	while (wait==0)
	{
		POLLING;
	}
}
#endif /* VRAM_DEBUG */

/*********************************************************************
						 VRAM MEMORY CACHE MANAGER
 *********************************************************************/

/******************************************************************************
 Function: void init_vram_cache(WORD *vmem_list)

 By: David Schwartz

 Date: Dec 1994

 Parameters: vmem_list ptr to vram data

 Returns: None

 Description: 	resets vram cache manager & inits memory manager
******************************************************************************/
void init_vram_cache(WORD *vmem_list)
{
	int i;

	valloc_init(vmem_list);

	/* init cache */
	for (i=0;i<MAX_VRAMMEM;i++)
		memset(vram_cache+i,0,sizeof(VRAMMEM));
#ifdef RT65_DEFER_PIT
    rt_pit65_release();
#endif

	return;
}

/******************************************************************************
 Function: WORD alloc_vram_mem(void *img,OHEADER *tinfo)

 By: David Schwartz

 Date: Dec 1994

 Parameters: img - img to load
			 tinfo - ptr to return area for data
			 tinfo->t_width - width of object
			 tinfo->t_height - height of object

 Returns: texture info in *tinfo
		  cache entry number (0-MAX_VRAMMEM-1)
		  VCACHE_FAILED  - unable to alloc in cache (TRAP)

 Description: 	searches the cache to see if img has been loaded
				if found
						inc cnt if not permanent
					returns back header info
				not found
					allocates vram and load image
					inc cnt
					retruns back header info

NOTE: if there is not enough cache entries, function will TRAP!
******************************************************************************/
#ifdef RT46_NATIVE_SPRITES
/* Restore full source allocation, then apply any caller's crop to its view.
   Cached allocation bounds remain intact for later reference release. */
WORD alloc_vram_sprite46_legacy(void *img,OHEADER *view)
{
    OHEADER full;
    WORD slot;
    int w,h;
    if(!rt_sprite46_size(img,&w,&h)) return alloc_vram_legacy(img,view,VCACHE_FAILED);
    full=*view; full.t_width=w; full.t_height=h;
    slot=alloc_vram_legacy(img,&full,VCACHE_FAILED);
    if(slot!=VCACHE_FAILED)
    {
        full.t_xoffset+=(int)view->t_xoffset-2;
        full.t_yoffset+=(int)view->t_yoffset-1;
        full.t_width=view->t_width; full.t_height=view->t_height;
        *view=full;
    }
    return slot;
}
#endif
#ifdef RT46_CHECK_SPRITES
static void sprite46_expect(int valid)
{
    extern void rt_fatal(const char *);
    if(!valid) { S255(rt46_sprite[6]++); rt_fatal("native sprite cache transition mismatch"); }
    S255(rt46_sprite[9]++);
}
static void sprite46_cache_check(void *img,OHEADER *info)
{
    static int done;
    OHEADER copy;
    WORD slot,refs,native;
    unsigned long invalid[2];
    if(done) return;
    done=1; copy=*info;
    invalid[0]=0x4d4b3343; invalid[1]=0xffff0000;
    sprite46_expect(!rt_sprite46_source(0,copy.t_width,copy.t_height));
    sprite46_expect(!rt_sprite46_source(invalid,copy.t_width,copy.t_height));
    sprite46_expect(!rt_sprite46_source(img,copy.t_width+1,copy.t_height));
    slot=alloc_vram_legacy(img,&copy,VCACHE_FAILED);
    sprite46_expect(slot<MAX_VRAMMEM);
    refs=vram_cache[slot].v_cnt;
    native=alloc_vram_mem(img,&copy,slot);
    sprite46_expect(native==VCACHE_CEL46 && copy.t_width==info->t_width && copy.t_height==info->t_height);
    sprite46_expect(vram_cache[slot].v_cnt==(refs==VRAM_PERM ? refs : refs-1));
    dealloc_vram_mem(native); dealloc_vram_mem(VCACHE_NATIVE); dealloc_vram_mem(VCACHE_FAILED);
    native=alloc_vram_mem(img,&copy,native);
    sprite46_expect(native==VCACHE_CEL46);
    slot=alloc_vram_legacy(img,&copy,native);
    sprite46_expect(slot<MAX_VRAMMEM);
    dealloc_vram_mem(slot);
    copy=*info; copy.t_width--; copy.t_xoffset=3; copy.t_yoffset=1;
    slot=alloc_vram_sprite46_legacy(img,&copy);
    sprite46_expect(slot<MAX_VRAMMEM);
    sprite46_expect(copy.t_width==info->t_width-1 && copy.t_height==info->t_height &&
      copy.t_xoffset==vram_cache[slot].v_textinfo.t_xoffset+1 &&
      vram_cache[slot].v_textinfo.t_width==info->t_width);
    dealloc_vram_mem(slot);
}
#endif
#include "rt_label59.inc"
#include "rt_toasty60_cache.inc"
#ifdef RT64_PIT
#include "rt_pit64_cache.inc"
#endif
#ifdef RT168_TILES
extern void *RT168_ANIMS[],*RT168_ANIMS_END[];
extern int rt168_known(const void *);
#endif
extern int rt214_mk3c(const void *p);
#define VALLOC_MK3C(p) rt214_mk3c(p)
WORD alloc_vram_mem(void *img,OHEADER *tinfo,WORD ventry)
{
#ifdef RT214_BBOX
    int bb214v=(bb214_mark(0x40000000ul|((unsigned long)img&0xffffff)),0);
#endif
#ifdef RT214_ODD
    {extern volatile unsigned long rt214o[8];if((unsigned long)img&3){rt214o[1]++;rt214o[2]=(unsigned long)img;rt214o[3]=(unsigned long)tinfo->t_width|((unsigned long)tinfo->t_height<<16);}else rt214o[4]++;}
#endif
#ifdef RT198_PIT
    {extern int rt198_gore_img(const void *);if(rt198_gore_img(img)){dealloc_vram_mem(ventry);return VCACHE_NATIVE;}}   /* v198: the mulch */
#endif
#ifdef RT168_TILES
    /* v168: papers and leaves (v170: any stage's animated scenery) are drawn from their stage tile (rt168_tile). */
#ifdef RT201_PSEL
    {extern void *psel_anims[],*psel_module[];   /* v201: the select screen's images are tiles of its own bank */
     if((unsigned long)img-(unsigned long)psel_anims<(unsigned long)psel_module-(unsigned long)psel_anims && rt168_known(img)){dealloc_vram_mem(ventry);return VCACHE_NATIVE;}}
#endif
    if((unsigned long)img-(unsigned long)RT168_ANIMS<(unsigned long)RT168_ANIMS_END-(unsigned long)RT168_ANIMS && rt168_known(img))
    {
        dealloc_vram_mem(ventry);return VCACHE_NATIVE;
    }
#endif
#ifdef RT60_NATIVE
    if(img==(const char*)TOASTY+16 && toasty60_view(img,tinfo)) {
#ifdef RT60_CHECK
        if(!toasty60_cache_testing)toasty60_cache_check();
#endif
        dealloc_vram_mem(ventry);rt60_toasty[1]++;return VCACHE_NATIVE;
    }
#endif
#ifdef RT59_NATIVE
    {
    int native_label=label59_view(img,tinfo);
    if(native_label) {
#ifdef RT59_CHECK
        if(!label59_testing)label59_check();
#endif
        dealloc_vram_mem(ventry);rt59_native[native_label]++;return VCACHE_NATIVE;
    }
    }
#endif
#ifdef RT46_NATIVE_SPRITES
    if(img && VALLOC_MK3C(img) && rt_sprite46_source(img,tinfo->t_width,tinfo->t_height))
    {
#ifdef RT46_CHECK_SPRITES
        sprite46_cache_check(img,tinfo);
#endif
        dealloc_vram_mem(ventry);
        tinfo->tpage=0; tinfo->t_xoffset=2; tinfo->t_yoffset=1;
        S255(rt46_sprite[1]++);
        return VCACHE_CEL46;
    }
#endif
#ifndef RT41_LEGACY_CACHE
    if (rt_blood41_source(img,tinfo->t_width,tinfo->t_height))
    {
        dealloc_vram_mem(ventry);
        tinfo->tpage=0;
        tinfo->t_xoffset=0;
        tinfo->t_yoffset=0;
        rt41_stats[1]++;
        return VCACHE_NATIVE;
    }
#endif
#ifdef RT44_NATIVE_EFFECTS
    if (rt_effect44_source(img,tinfo->t_width,tinfo->t_height))
    {
        dealloc_vram_mem(ventry);
        tinfo->tpage=0; tinfo->t_xoffset=0; tinfo->t_yoffset=0;
        rt44_effects[1]++;
        return VCACHE_NATIVE;
    }
#endif
#ifdef RT64_PIT
    if(pit64_view(img,tinfo)){dealloc_vram_mem(ventry);rt64_pit[5]++;return VCACHE_NATIVE;}
#endif
    return alloc_vram_legacy(img,tinfo,ventry);
}

#ifdef RT168_VHINT
static WORD vhint168[64]={MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM,MAX_VRAMMEM};
#endif
WORD alloc_vram_legacy(void *img,OHEADER *tinfo,WORD ventry)
{
    WORD i=0, size, vx, vy;
    ADDRESS *vptr;
    VRAMMEM *vmem;
    WORD vfind=VCACHE_FAILED;
    rt57_event(RT57_VRAM,img,0,0,0,tinfo->t_width,tinfo->t_height,ventry,0);
    rt41_stats[2]++;
#if defined(RT216_FATALTEST) || defined(RT184_MOVES)
    {extern volatile unsigned long rt63_bench[];static volatile unsigned long lg[2+3*40]={0x4c454731};unsigned long k;
#ifdef RT184_MOVES
     static volatile unsigned long rt216ft[8]={0,0,0,0,1};
#else
     extern volatile unsigned long rt216ft[];
#endif
     if(rt216ft[4]){for(k=0;k<lg[1]&&lg[2+3*k]!=(unsigned long)img;k++);
      if(k<lg[1])lg[4+3*k]++;else if(k<40){lg[2+3*k]=(unsigned long)img;lg[3+3*k]=((unsigned long)tinfo->t_width<<16)|tinfo->t_height;lg[4+3*k]=1;lg[1]++;}}}
#endif
    if(img && VALLOC_MK3C(img))
    {
        S255(rt46_sprite[10]++);
        rt44_event(6,img,0,0,0,tinfo->t_width,tinfo->t_height,0,0,0,0);
    }
#ifdef RT168_VHINT
    /* v168: the slot an image was last found in. The scan below finds the
       same slot (an image has at most one live entry), only slower. */
    {
        WORD h=vhint168[((unsigned long)img>>2^(unsigned long)img>>9)&63];
        if(h<MAX_VRAMMEM && vram_cache[h].v_imgptr==img && vram_cache[h].v_cnt>0)
        {
            vmem=vram_cache+h;
            if (ventry==h) return(h);
            else dealloc_vram_mem(ventry);
            *tinfo=vmem->v_textinfo;
            if (vmem->v_cnt!=VRAM_PERM) vmem->v_cnt++;
            return(h);
        }
    }
#endif
	while (i<MAX_VRAMMEM)
	{
        rt41_stats[3]++;
		vmem=vram_cache+i;

		if (vfind==VCACHE_FAILED && vmem->v_cnt==0)	// find avail entry
			vfind=i;

		if (vmem->v_imgptr==img && vmem->v_cnt>0)
		{
			if (ventry==i)					// find entry current allocated to object, do nada
				return(i);
			else dealloc_vram_mem(ventry);	// release prev image

			/* found entry */
			*tinfo=vmem->v_textinfo;		// copy texture info

			if (vmem->v_cnt!=VRAM_PERM)		// if not perm, inc count
				vmem->v_cnt++;
#ifdef RT168_VHINT
			vhint168[((unsigned long)img>>2^(unsigned long)img>>9)&63]=i;
#endif
			return(i);
		}
		else i++;
	}

	/* no entry found */
	if (vfind==VCACHE_FAILED)
		return(VCACHE_FAILED);
	else
	{
		/* release prev image */
		dealloc_vram_mem(ventry);

		/* setup a new entry */
		vmem=vram_cache+vfind;

		vmem->v_cnt=1;						// entry has one obj using it

		/* memory allocation code */

#if 0
		/* NOTE THE ONE FACTOR IS BECAUSE OF THE SONY TEXTURE PAGE FLIP BUG CANT BE LEFT CORNER ALIGNED */
		/* two factor because you cant load an even width texture on an odd boundary */
		tinfo->tpage=valloc_rect(tinfo->t_width+2,tinfo->t_height+1,&(tinfo->t_xoffset),&(tinfo->t_yoffset));

		tinfo->t_xoffset+=2;
		tinfo->t_yoffset++;
#endif

		tinfo->tpage=valloc_rect(tinfo->t_width+2,tinfo->t_height,&(tinfo->t_xoffset),&(tinfo->t_yoffset));
		tinfo->t_xoffset+=2;

		/* load data */
		vx=((tinfo->tpage&0x000f)<<6)+((tinfo->t_xoffset)/2);
		{ volatile int tp_=tinfo->tpage; vy=((tp_&0x0010)<<4)+tinfo->t_yoffset; }	/* 3DO: armcc -zas1 dropped the 0x0010 bit of the halfword (vy lost 256) */

		vmem->v_textinfo=*tinfo;			// return info has all data, set cache


/*************************************************
	COMPRESSION CODE
*************************************************/
		{ extern int rt_vimg(void *,int,int,int,int);	/* 3DO: registered, decoded once when first drawn */
		  if (!rt_vimg(img,vx,vy,(tinfo->t_width+3)&(~3),tinfo->t_height)) {
		vptr=(ADDRESS *)uncompress_image((BYTE *)(img));
/*************************************************
	COMPRESSION CODE
*************************************************/
		LOADTPAGE(vptr,TEXTURE_MODE,TRANS_RATE,vx,vy,(tinfo->t_width+3)&(~3),tinfo->t_height);
		  } }
		vmem->v_imgptr=img;
#ifdef RT168_VHINT
		vhint168[((unsigned long)img>>2^(unsigned long)img>>9)&63]=vfind;
#endif
		return(vfind);
	}
}

/******************************************************************************
 Function: void dealloc_vram_mem(WORD vcache_entry)

 By: David Schwartz

 Date: Dec 1994

 Parameters: vcache entry - index into cache of entry used

 Returns: None

 Description: 	removes one from cnt of entry supplied and
				if cnt goes to zero, unallocates block if not
				perm
******************************************************************************/
void dealloc_vram_mem(WORD vcache_entry)
{
	VRAMMEM *vmem;
	OHEADER *vhead;
	WORD size;

    if (vcache_entry==VCACHE_FAILED || vcache_entry==VCACHE_NATIVE || vcache_entry==VCACHE_CEL46)
		return;

	vmem=vram_cache+vcache_entry;

	if (vmem->v_cnt!=VRAM_PERM) 					// if perm ignore dealloc
	{
		if ((--vmem->v_cnt)==0)
		{
			vmem->v_imgptr=NULL;					// clear key

			/* cnt of objs using image is none, release vram mem */
			vhead=&(vmem->v_textinfo);

			/* release vram memory */

			/* -1 factor is to deal with the fact that we allocate the texture 1 less then then
			   xoffset, however in fixing the sony flip bug we allocated 1 more */
			vfree_rect(vhead->tpage,vhead->t_xoffset-2,vhead->t_yoffset);
		}
	}

	return;
}

/******************************************************************************
 Function: void flush_vram_mem(void)

 By: David Schwartz

 Date: Dec 1994

 Parameters: None

 Returns: None

 Description: 	looks at all vram cache entries and flushes any non perm vram
******************************************************************************/
void flush_vram_mem(void)
{
	short i=0;
	VRAMMEM *vmem;
	OHEADER *vhead;

	while (i<MAX_VRAMMEM)
	{
		vmem=vram_cache+i;

		if (vmem->v_cnt!=VRAM_PERM && vmem->v_cnt!=0) 					// if perm ignore dealloc
		{
			/* flush and non perm non zero entry */
			vmem->v_cnt=0;

			vmem->v_imgptr=NULL;					// clear key

			/* cnt of objs using image is none, release vram mem */
			vhead=&(vmem->v_textinfo);

			/* release vram memory */
			/* -1 factor is to deal with the fact that we allocate the texture 1 less then then
			   xoffset, however in fixing the sony flip bug we allocated 1 more */
			vfree_rect(vhead->tpage,vhead->t_xoffset-2,vhead->t_yoffset);
		}

		i++;						// next entry
	}
	return;
}

/******************************************************************************
 Function: WORD alloc_vram_perm(OIMGTBL *permimg,void *heapptr,WORD vx,WORD vy)

 By: David Schwartz

 Date: Dec 1994

 Parameters: permimg - image info to perm load
			 heapptr - start of heap for image (addr base)
			 vx - x pos in vram to load image
			 vy - y pos in vram to load image

 Returns: vcache entry to load data

 Description: 	find an empty slot in vram cache mem and allocates a perm
				entry based on supplies data

NOTE: if there is not enough cache entries, function will TRAP!
******************************************************************************/
WORD alloc_vram_perm(OIMGTBL *permimg,void *heapptr,WORD vx,WORD vy)
{
	short i=0;
	VRAMMEM *vmem;
	OHEADER *vtinfo;
	ADDRESS *frame;

	while (i<MAX_VRAMMEM)
	{
		vmem=vram_cache+i;

		if (vmem->v_cnt==0)							// find avail entry
		{
			vtinfo=&(vmem->v_textinfo);				// ptr to header info

			vmem->v_cnt=VRAM_PERM;					// set entry as permanent

			/* setup header info */
			(*(ADDRESS * *)((char *)&((vmem->v_imgptr)) + (sizeof((vmem->v_imgptr)) > sizeof(ADDRESS *) ? sizeof((vmem->v_imgptr)) - sizeof(ADDRESS *) : 0)))=frame=(ADDRESS *)COMPUTE_ADDR(heapptr,(LONG)(permimg->isagptr));		// get img ptr
			vtinfo->t_width=permimg->size.u.xpos;				   // set width of image
			vtinfo->t_height=permimg->size.u.ypos;				   // set height of image
			vtinfo->t_xoffset=(vx%128)*2;						   // set x offset within tpage
			vtinfo->t_yoffset=(vy%256);							   // set y offset within tpage

/* if ever used need to implement compression */
			LOCKUP;

			/* load tpage */
			vtinfo->tpage=LOADTPAGE(frame,TEXTURE_MODE,TRANS_RATE,vx,vy,(vtinfo->t_width+3)&(~3),vtinfo->t_height);

			return(i);
		}
		else i++;
	}

	ermac(15);
	return(VCACHE_FAILED);
}

/******************************************************************************
 Function: void alloc_vram_perm_bg_list(ADDRESS *bglist,void *heap)

 By: David Schwartz

 Date: Feb 1995

 Parameters: bglist - list of images to alloc
			 heap -  ptr to start of data heap for images

 Returns: None

 Description: 	This routine reads through a 0 terminated lists and allocs a vcache entry
******************************************************************************/
void alloc_vram_perm_bg_list(ADDRESS *bglist,void *heap)
{
	while (*bglist!=NULL)
	{
		alloc_vram_perm_bg((OIMGTBL *)(GET_LONG(bglist)),heap);
		bglist++;
	}

}

/******************************************************************************
 Function: WORD alloc_vram_perm_bg(OIMGTBL *permimg,void *heapptr)

 By: David Schwartz

 Date: Dec 1994

 Parameters: permimg - image info to perm load
			 heapptr - start of heap for image (addr base)
			 vx - x pos in vram to load image
			 vy - y pos in vram to load image

 Returns: vcache entry to load data

 Description: 	find an empty slot in vram cache mem and allocates a perm
				background animation entry based on supplies data.  This routine
				does not load the image into memory since it should already be there.
				The isagptr of the permimg info is different then that of the
				normal image.  The ptr now pts to an OHEADER entry.  This entry will contain
				all information located for the bg ani piece.  This routine must be called for all
				ani piece that use this structure, before that are requested to draw.  If this happens then
				the program will work fine.  If it does not happen, and a request to draw is made using alloc_vram_mem
				before the perm image is setup the program will crash and burn since the isagptr is different in alloc_vram_mem.

 Structure Info:
	Background animation OIMGTBL entry setup:

	bg_anim_label
		dw	bgheader_ptr
		dh	width,height,anixoff,aniyoff
		dw	palptr [optional]

	bgheader_ptr
		dh	tpage offset,tpage xoff,tpage yoff,0

NOTE: if there is not enough cache entries, function will TRAP!
******************************************************************************/
WORD alloc_vram_perm_bg(OIMGTBL *permimg,void *heapptr)
{
	short i=0;
	VRAMMEM *vmem;
	OHEADER *vtinfo;
	OBGHEADER *bghead;

#ifdef RT59_NATIVE
    {
        OHEADER view;
        const void *image=(const void*)COMPUTE_ADDR(heapptr,(LONG)(permimg->isagptr));
        if(label59_view(image,&view))
            {rt59_native[4]++;return VCACHE_NATIVE;}
    }
#endif
#ifdef RT60_NATIVE
    {
        OHEADER view;const void *image=(const void*)COMPUTE_ADDR(heapptr,(LONG)(permimg->isagptr));
        if(toasty60_view(image,&view)){rt60_toasty[2]++;return VCACHE_NATIVE;}
    }
#endif
#ifdef RT64_PIT
    {OHEADER view;const void *image=(const void*)COMPUTE_ADDR(heapptr,(LONG)(permimg->isagptr));
    if(pit64_view(image,&view)){rt64_pit[6]++;return VCACHE_NATIVE;}}
#endif
	while (i<MAX_VRAMMEM)
	{
		vmem=vram_cache+i;

		if (vmem->v_cnt==0)							// find avail entry
		{
			vtinfo=&(vmem->v_textinfo);				// ptr to header info

			vmem->v_cnt=VRAM_PERM;					// set entry as permanent

			/* setup header info */
			(*(ADDRESS * *)((char *)&((vmem->v_imgptr)) + (sizeof((vmem->v_imgptr)) > sizeof(ADDRESS *) ? sizeof((vmem->v_imgptr)) - sizeof(ADDRESS *) : 0)))=(*(ADDRESS * *)((char *)&(bghead) + (sizeof(bghead) > sizeof(ADDRESS *) ? sizeof(bghead) - sizeof(ADDRESS *) : 0)))=(ADDRESS *)COMPUTE_ADDR(heapptr,(LONG)(permimg->isagptr));
			vtinfo->t_width=permimg->size.u.xpos;				   // set width of image
			vtinfo->t_height=permimg->size.u.ypos;				   // set height of image

			/* setup tpage info */
			vtinfo->t_xoffset=bghead->t_xoffset;						   	// set x offset within tpage
			vtinfo->t_yoffset=bghead->t_yoffset;							// set y offset within tpage
			vtinfo->tpage=(bghead->tpage<<1)+bkgd_base_tpage;				// factor in base background tpage

			return(i);
		}
		else i++;
	}

	ermac(15);
	return(VCACHE_FAILED);
}


