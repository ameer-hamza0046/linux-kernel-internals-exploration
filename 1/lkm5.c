#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/module.h>
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/pgtable.h>
#include <linux/moduleparam.h>
#include <linux/sched/mm.h>
#include <linux/mm.h>
#include <linux/pagewalk.h>
#include <linux/huge_mm.h>
#include <linux/pgtable.h>

MODULE_DESCRIPTION("LKM5");
MODULE_AUTHOR("CS695");
MODULE_LICENSE("GPL");

static int pid=1;
module_param(pid, int, 0);
MODULE_PARM_DESC(pid, "PID of the process");

struct thp_stats {
	unsigned long thp_count;
	unsigned long thp_size;
};

static void thp_gather_stats(struct mm_struct* mm, struct vm_area_struct *vma, struct thp_stats *thp)
{
	pgd_t *pgd;
    p4d_t *p4d;
    pud_t *pud;
    pmd_t *pmd;

	/* Used in alternative way */
	// struct page *page;
    
    for (unsigned long vaddr = vma->vm_start; vaddr < vma->vm_end;) {
        if (vaddr & (PAGE_SIZE - 1))
            pr_info("[LKM5] Error in iteration\n");
		int thp_present = 0;

		/* Alternative way */
		// if (!(get_user_pages_remote(mm, vaddr, 1, 0, &page, &vma, NULL) <= 0)) {
		// 	if (PageTransHuge(page)) {
		// 		thp->thp_size += HPAGE_PMD_SIZE;
		// 		thp->thp_count++;
		// 		vaddr += HPAGE_PMD_SIZE;
		// 		put_page(page);
		// 		continue;
		// 	}
		// 	put_page(page);
		// 	vaddr += PAGE_SIZE;
		// }

		/* Page table walk */
		pgd = pgd_offset(mm, vaddr);
		if (pgd_none(*pgd) || pgd_bad(*pgd))
			continue;

		p4d = p4d_offset(pgd, vaddr);
		if (p4d_none(*p4d) || p4d_bad(*p4d))
			continue;

		pud = pud_offset(p4d, vaddr);
		if(pud_none(*pud) || pud_bad(*pud)) 
			continue;

		pmd = pmd_offset(pud, vaddr);
		if(!pmd_present(*pmd))
			continue;
		
		if (pmd && pmd_trans_huge(*pmd))
			thp_present = 1;

		if (thp_present) {
			thp->thp_size += HPAGE_PMD_SIZE;
            thp->thp_count++;
			vaddr += HPAGE_PMD_SIZE;
		} else 
			vaddr += PAGE_SIZE;
    }
}



static int __init print_thp_size(void)
{
	struct task_struct *task;
	struct mm_struct *mm;

	unsigned long local_thp_size = 0;
    unsigned long local_thp_count = 0;

	if (!has_transparent_hugepage()) {
		pr_info("[LKM5] Transparent hugepage is not supported\n");
		return 0;
	}

	task = pid_task(find_vpid(pid), PIDTYPE_PID);
	if (task == NULL) {
		pr_info("[LKM5] Process with PID: %d not found\n", pid);
		return 0;
	}
	mm = task -> mm;
	if (mm != NULL) {
		struct vm_area_struct *vma;

		VMA_ITERATOR(iter, mm, 0);

        for_each_vma(iter, vma) {
			struct thp_stats thp;
			memset(&thp, 0, sizeof(thp));

			thp_gather_stats(mm, vma, &thp);
			local_thp_count += thp.thp_count;
			local_thp_size += thp.thp_size;
        }

		local_thp_size /= 1024;

		pr_info("[LKM5] THP Size: %lu KiB, THP count: %lu\n", local_thp_size, local_thp_count);
	}
	else
		pr_info("[LKM5] mm is NULL\n");

	return 0;
}

static void __exit exit_module(void)
{
	pr_info("[LKM5] Module LKM5 Unloaded\n");
}

module_init(print_thp_size);
module_exit(exit_module);
